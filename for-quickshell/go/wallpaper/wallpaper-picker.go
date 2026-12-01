package main

import (
	"bytes"
	"encoding/json"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"sync"

	"github.com/BurntSushi/toml"
)

// ─── Конфиг ─────────────────────────────────────────────────────────────────

type Config struct {
	Settings SettingsConfig `toml:"settings"`
	Dirs     DirsConfig     `toml:"dirs"`
	State    StateConfig    `toml:"state"`
}

type SettingsConfig struct {
	StaticType string `toml:"static_type"` // "jpg", "png", "webp" и т.д.
}

type DirsConfig struct {
	ImageDirs []string `toml:"image_dirs"`
	VideoDirs []string `toml:"video_dirs"`
	ShaderDir string   `toml:"shader_dir"`
}

type StateConfig struct {
	Mode        string `toml:"mode"`
	Wallpaper   string `toml:"wallpaper"`
	Shader      string `toml:"shader"`
	ColorScheme string `toml:"colorscheme"`
}

var configPath = homeDir(".config/JES/wallpaper.toml")

var currentColorScheme string

func homeDir(rel string) string {
	h, _ := os.UserHomeDir()
	return filepath.Join(h, rel)
}

func expandHome(p string) string {
	if strings.HasPrefix(p, "~/") {
		return filepath.Join(homeDir(""), p[2:])
	}
	return p
}

// ─── Пути относительно бинарника ────────────────────────────────────────────

// binDir возвращает директорию запущенного бинарника (симлинки резолвятся).
// Если определить не удалось — возвращает ".".
func binDir() string {
	exe, err := os.Executable()
	if err != nil {
		return "."
	}
	if resolved, err := filepath.EvalSymlinks(exe); err == nil {
		exe = resolved
	}
	return filepath.Dir(exe)
}

// jesRoot возвращает корень JES — директорию, где лежат matugen/, quickshell/, ...
// Бинарь ожидается в <root>/quickshell/<что-то>/binary, поэтому <root> = binDir/../..
// Переопределяется переменной окружения JES_ROOT (удобно для `go run`).
func jesRoot() string {
	if v := os.Getenv("JES_ROOT"); v != "" {
		return filepath.Clean(v)
	}
	candidate := filepath.Clean(filepath.Join(binDir(), "..", ".."))

	// Sanity check: хотя бы один ожидаемый подкаталог должен существовать
	for _, probe := range []string{"matugen", "quickshell"} {
		if _, err := os.Stat(filepath.Join(candidate, probe)); err == nil {
			return candidate
		}
	}

	// Fallback на классическую установку в ~/.local/JES
	return homeDir(".local/JES")
}

// jesPath склеивает путь относительно корня JES.
func jesPath(rel string) string {
	return filepath.Join(jesRoot(), rel)
}

func loadConfig() Config {
	var cfg Config
	if _, err := toml.DecodeFile(configPath, &cfg); err != nil {
		fmt.Fprintf(os.Stderr, "[wp] config error: %v\n", err)
		return cfg
	}
	// Значение по умолчанию для static_type
	if cfg.Settings.StaticType == "" {
		cfg.Settings.StaticType = "jpg"
	}
	for i, d := range cfg.Dirs.ImageDirs {
		cfg.Dirs.ImageDirs[i] = expandHome(d)
	}
	for i, d := range cfg.Dirs.VideoDirs {
		cfg.Dirs.VideoDirs[i] = expandHome(d)
	}
	cfg.Dirs.ShaderDir = expandHome(cfg.Dirs.ShaderDir)
	cfg.State.Wallpaper = expandHome(cfg.State.Wallpaper)
	if cfg.State.ColorScheme != "" {
		currentColorScheme = cfg.State.ColorScheme
	} else {
		currentColorScheme = "scheme-tonal-spot"
	}
	return cfg
}

func saveState(mode, wallpaper, shader, colorscheme string) {
	data, err := os.ReadFile(configPath)
	if err != nil {
		fmt.Fprintf(os.Stderr, "[wp] saveState read: %v\n", err)
		return
	}
	newState := fmt.Sprintf("[state]\nmode      = %q\nwallpaper = %q\nshader    = %q\ncolorscheme = %q\n",
		mode, wallpaper, shader, colorscheme)
	content := string(data)
	if idx := strings.Index(content, "\n[state]"); idx != -1 {
		content = content[:idx+1] + newState
	} else if idx := strings.Index(content, "[state]"); idx != -1 {
		content = content[:idx] + newState
	} else {
		content += "\n" + newState
	}
	if err := os.WriteFile(configPath, []byte(content), 0644); err != nil {
		fmt.Fprintf(os.Stderr, "[wp] saveState write: %v\n", err)
	}
}

// ─── Кэш ────────────────────────────────────────────────────────────────────

var (
	cacheDir    = homeDir(".cache/JES/walls")
	previewDir  = homeDir(".cache/JES/wall_prevs")
	staticCache = filepath.Join(cacheDir, "no-live-bg.jpg")
	videoCache  = filepath.Join(cacheDir, "live-bg.mp4")
	videoFrame  = filepath.Join(cacheDir, "video-frame.jpg")
)

// ─── Типы ────────────────────────────────────────────────────────────────────

type WallEntry struct {
	Path  string `json:"path"`
	Name  string `json:"name"`
	Type  string `json:"type"`
	Thumb string `json:"thumb"`
}

type StateJSON struct {
	Mode        string `json:"mode"`
	Wallpaper   string `json:"wallpaper"`
	Shader      string `json:"shader"`
	WallType    int    `json:"wallType"`
	ColorScheme string `json:"colorscheme"`
}

func modeToWallType(mode string) int {
	switch mode {
	case "image":
		return 1
	case "shader":
		return 2
	case "video":
		return 3
	}
	return 1
}

// ─── Сбор файлов ─────────────────────────────────────────────────────────────

func thumbName(path string) string {
	h := uint32(5381)
	for _, c := range path {
		h = h*33 + uint32(c)
	}
	return fmt.Sprintf("thumb_%08x.jpg", h)
}

func collectByDirs(dirs []string, exts map[string]bool, kind string) []WallEntry {
	var entries []WallEntry
	for _, dir := range dirs {
		des, err := os.ReadDir(dir)
		if err != nil {
			continue
		}
		for _, de := range des {
			if de.IsDir() {
				continue
			}
			ext := strings.ToLower(filepath.Ext(de.Name()))
			if !exts[ext] {
				continue
			}
			fullPath := filepath.Join(dir, de.Name())
			entries = append(entries, WallEntry{
				Path:  fullPath,
				Name:  de.Name(),
				Type:  kind,
				Thumb: filepath.Join(previewDir, thumbName(fullPath)),
			})
		}
	}
	return entries
}

func collectShaders(dir string) []WallEntry {
	var entries []WallEntry
	des, err := os.ReadDir(dir)
	if err != nil {
		fmt.Fprintf(os.Stderr, "[wp] shader dir not found: %s: %v\n", dir, err)
		return entries
	}

	seen := map[string]bool{}

	for _, de := range des {
		if de.IsDir() {
			continue
		}
		ext := strings.ToLower(filepath.Ext(de.Name()))
		if ext != ".frag" && ext != ".qsb" {
			continue
		}

		name := de.Name()
		for {
			stripped := strings.TrimSuffix(name, filepath.Ext(name))
			if stripped == name {
				break
			}
			name = stripped
		}

		if seen[name] {
			continue
		}
		seen[name] = true

		fullPath := filepath.Join(dir, de.Name())
		entries = append(entries, WallEntry{
			Path:  fullPath,
			Name:  name,
			Type:  "shader",
			Thumb: "",
		})
	}
	return entries
}

func detectImageType(path string) (realType string, isJPEG bool) {
	f, err := os.Open(path)
	if err != nil {
		return "unknown", false
	}
	defer f.Close()

	buf := make([]byte, 12)
	n, _ := f.Read(buf)
	if n < 4 {
		return "too_small", false
	}
	data := buf[:n]

	if bytes.HasPrefix(data, []byte{0xFF, 0xD8}) {
		return "jpeg", true
	}
	if bytes.HasPrefix(data, []byte{0x89, 0x50, 0x4E, 0x47}) {
		return "png", false
	}
	if n >= 12 && bytes.HasPrefix(data, []byte("RIFF")) && bytes.HasPrefix(data[8:], []byte("WEBP")) {
		return "webp", false
	}
	return "unknown", false
}

// ensureJPEG конвертирует изображение в целевой формат (targetExt) и возвращает путь к новому файлу.
// Если overwriteOriginal == true, исходник заменяется новым файлом (с расширением targetExt).
// Если false, создаётся файл с суффиксом .fixed.targetExt.
func ensureJPEG(path string, overwriteOriginal bool, targetExt string) (string, error) {
	realType, isJPEG := detectImageType(path)
	currentExt := strings.ToLower(filepath.Ext(path))
	targetExtWithDot := "." + strings.ToLower(targetExt)

	if currentExt == targetExtWithDot {
		if (targetExt == "jpg" || targetExt == "jpeg") && isJPEG {
			return path, nil
		}
		if targetExt == "png" && realType == "png" {
			return path, nil
		}
		if targetExt == "webp" && realType == "webp" {
			return path, nil
		}
		// Иначе конвертируем
	}

	dir := filepath.Dir(path)
	base := strings.TrimSuffix(filepath.Base(path), filepath.Ext(path))
	var outputPath string
	if overwriteOriginal {
		outputPath = filepath.Join(dir, base+"."+targetExt)
	} else {
		outputPath = filepath.Join(dir, base+".fixed."+targetExt)
	}

	tmpFile, err := os.CreateTemp(dir, "tmp_fix_*."+targetExt)
	if err != nil {
		return "", fmt.Errorf("failed to create temp file: %w", err)
	}
	tmpPath := tmpFile.Name()
	tmpFile.Close()
	defer os.Remove(tmpPath)

	cmd := exec.Command("ffmpeg", "-i", path, "-q:v", "2", "-y", tmpPath)
	if err := cmd.Run(); err != nil {
		return "", fmt.Errorf("ffmpeg conversion failed: %w", err)
	}

	if overwriteOriginal {
		if path != outputPath {
			if err := os.Remove(path); err != nil && !os.IsNotExist(err) {
				return "", fmt.Errorf("failed to remove original: %w", err)
			}
		}
		if err := os.Rename(tmpPath, outputPath); err != nil {
			data, err := os.ReadFile(tmpPath)
			if err != nil {
				return "", err
			}
			if err := os.WriteFile(outputPath, data, 0644); err != nil {
				return "", err
			}
		}
		return outputPath, nil
	}

	if err := os.Rename(tmpPath, outputPath); err != nil {
		data, err := os.ReadFile(tmpPath)
		if err != nil {
			return "", err
		}
		if err := os.WriteFile(outputPath, data, 0644); err != nil {
			return "", err
		}
	}
	return outputPath, nil
}

// ─── Команды ─────────────────────────────────────────────────────────────────

func cmdListTab(tab, search string) {
	cfg := loadConfig()
	search = strings.TrimSpace(search)
	var entries []WallEntry

	switch tab {
	case "image":
		entries = collectByDirs(cfg.Dirs.ImageDirs, map[string]bool{
			".jpg": true, ".jpeg": true, ".png": true, ".webp": true,
		}, "image")
	case "video":
		entries = collectByDirs(cfg.Dirs.VideoDirs, map[string]bool{
			".mp4": true, ".webm": true, ".mkv": true,
		}, "video")
	case "shader":
		entries = collectShaders(cfg.Dirs.ShaderDir)
	}

	if search != "" {
		filtered := entries[:0]
		lowerSearch := strings.ToLower(search)

		if strings.HasPrefix(lowerSearch, "/d") {
			rest := search[2:]
			pathSearch := strings.ToLower(strings.TrimSpace(rest))
			for _, e := range entries {
				if strings.Contains(strings.ToLower(e.Path), pathSearch) {
					filtered = append(filtered, e)
				}
			}
		} else {
			nameSearch := lowerSearch
			for _, e := range entries {
				if strings.Contains(strings.ToLower(e.Name), nameSearch) {
					filtered = append(filtered, e)
				}
			}
		}
		entries = filtered
	}

	if entries == nil {
		entries = []WallEntry{}
	}

	out, _ := json.Marshal(entries)
	fmt.Println(string(out))
}

// cleanFixedFiles удаляет все временные файлы с суффиксом .fixed.* в указанных директориях
func cleanFixedFiles(dirs []string) {
	for _, dir := range dirs {
		files, err := os.ReadDir(dir)
		if err != nil {
			continue
		}
		for _, f := range files {
			if !f.IsDir() && strings.Contains(f.Name(), ".fixed.") {
				path := filepath.Join(dir, f.Name())
				if err := os.Remove(path); err != nil {
					fmt.Fprintf(os.Stderr, "[wp] failed to remove %s: %v\n", path, err)
				} else {
					fmt.Printf("[wp] removed fixed file: %s\n", path)
				}
			}
		}
	}
}

func cmdFixWalls() {
	cfg := loadConfig()
	cleanFixedFiles(cfg.Dirs.ImageDirs)

	allExts := map[string]bool{
		".jpg": true, ".jpeg": true, ".png": true, ".webp": true,
	}
	entries := collectByDirs(cfg.Dirs.ImageDirs, allExts, "image")

	targetExt := cfg.Settings.StaticType

	var wg sync.WaitGroup
	sem := make(chan struct{}, 4)

	for _, e := range entries {
		wg.Add(1)
		go func(path string) {
			defer wg.Done()
			sem <- struct{}{}
			defer func() { <-sem }()

			realType, isJPEG := detectImageType(path)
			ext := strings.ToLower(filepath.Ext(path))

			var needFix bool
			if (targetExt == "jpg" || targetExt == "jpeg") && isJPEG && (ext == ".jpg" || ext == ".jpeg") {
				needFix = false
			} else if targetExt == "png" && realType == "png" && ext == ".png" {
				needFix = false
			} else if targetExt == "webp" && realType == "webp" && ext == ".webp" {
				needFix = false
			} else {
				needFix = true
			}

			if needFix && (realType == "png" || realType == "webp" || realType == "jpeg" || realType == "unknown") {
				fmt.Printf("Fixing %s (real: %s, ext: %s) -> converting to .%s\n", path, realType, ext, targetExt)
				newPath, err := ensureJPEG(path, true, targetExt)
				if err != nil {
					fmt.Fprintf(os.Stderr, "Failed to fix %s: %v\n", path, err)
				} else {
					fmt.Printf("Fixed: %s -> %s\n", path, newPath)
				}
			} else {
				fmt.Printf("Skipping %s (already %s)\n", path, targetExt)
			}
		}(e.Path)
	}
	wg.Wait()
	fmt.Println("fix-walls completed")
}

// ensureCache пересобирает кэш обоев, если для текущего стейта он отсутствует.
// QML рисует только ~/.cache/JES/walls/*, а строит их исключительно команда
// set — поэтому на чистой установке (кэш пуст) шелл показывает чёрный экран.
func ensureCache(cfg Config) {
	var missing bool
	switch cfg.State.Mode {
	case "image", "shader":
		_, err := os.Stat(staticCache)
		missing = err != nil
	case "video":
		_, err := os.Stat(videoCache)
		missing = err != nil
	default:
		return
	}
	if !missing {
		return
	}
	path := expandHome(cfg.State.Wallpaper)
	if path == "" {
		return
	}
	if _, err := os.Stat(path); err != nil {
		fmt.Fprintf(os.Stderr, "[wp] ensureCache: source missing: %v\n", err)
		return
	}
	self, err := os.Executable()
	if err != nil {
		return
	}
	cmd := exec.Command(self, "set", path, "false")
	cmd.Stderr = os.Stderr
	if err := cmd.Run(); err != nil {
		fmt.Fprintf(os.Stderr, "[wp] ensureCache: rebuild failed: %v\n", err)
	}
}

func cmdGetState() {
	cfg := loadConfig()
	ensureCache(cfg)
	s := StateJSON{
		Mode:        cfg.State.Mode,
		Wallpaper:   cfg.State.Wallpaper,
		Shader:      cfg.State.Shader,
		WallType:    modeToWallType(cfg.State.Mode),
		ColorScheme: currentColorScheme,
	}
	out, _ := json.Marshal(s)
	fmt.Println(string(out))
}

func cmdCacheAll() {
	cfg := loadConfig()
	os.MkdirAll(previewDir, 0755)

	imageExts := map[string]bool{".jpg": true, ".jpeg": true, ".png": true, ".webp": true}
	videoExts := map[string]bool{".mp4": true, ".webm": true, ".mkv": true}
	all := append(
		collectByDirs(cfg.Dirs.ImageDirs, imageExts, "image"),
		collectByDirs(cfg.Dirs.VideoDirs, videoExts, "video")...,
	)

	var wg sync.WaitGroup
	sem := make(chan struct{}, 6)

	for _, e := range all {
		if _, err := os.Stat(e.Thumb); err == nil {
			continue
		}
		wg.Add(1)
		go func(entry WallEntry) {
			defer wg.Done()
			sem <- struct{}{}
			defer func() { <-sem }()
			var cmd *exec.Cmd
			if entry.Type == "video" {
				cmd = exec.Command("ffmpeg",
					"-ss", "00:00:02", "-i", entry.Path,
					"-vframes", "1", "-vf", "scale=320:-1", "-q:v", "4",
					entry.Thumb, "-y")
			} else {
				cmd = exec.Command("ffmpeg",
					"-i", entry.Path,
					"-vf", "scale=320:-1", "-q:v", "4",
					entry.Thumb, "-y")
			}
			cmd.Stderr = nil
			_ = cmd.Run()
		}(e)
	}
	wg.Wait()
	fmt.Println("done")
}

func cmdCleanCache() {
	os.RemoveAll(previewDir)
	os.MkdirAll(previewDir, 0755)
	fmt.Println("done")
}

// runMatugen запускает matugen и выводит его stderr, чтобы ошибки не глотались.
func runMatugen(imagePath, scheme string, useConfig bool) error {
	args := []string{"image", imagePath, "-m", "dark", "-t", scheme, "--source-color-index", "0"}
	if useConfig {
		args = append(args, "-c", jesPath("matugen/config.toml"))
	}
	cmd := exec.Command("matugen", args...)
	cmd.Stderr = os.Stderr
	return cmd.Run()
}

func applyMatugen(imagePath string, double bool) {
	if imagePath == "" {
		return
	}
	if err := runMatugen(imagePath, currentColorScheme, true); err != nil {
		fmt.Fprintf(os.Stderr, "[wp] matugen with config failed: %v\n", err)
	}
	if double {
		if err := runMatugen(imagePath, currentColorScheme, false); err != nil {
			fmt.Fprintf(os.Stderr, "[wp] matugen without config failed: %v\n", err)
		}
	}
}

func cmdSet(path string, double bool) {
	if _, err := os.Stat(path); err != nil {
		fmt.Fprintln(os.Stderr, "file not found:", path)
		os.Exit(1)
	}

	ext := strings.ToLower(filepath.Ext(path))
	isVideo := ext == ".mp4" || ext == ".webm" || ext == ".mkv"
	os.MkdirAll(cacheDir, 0755)
	cfg := loadConfig()

	if isVideo {
		if err := copyFile(path, videoCache); err != nil {
			fmt.Fprintln(os.Stderr, "copy failed:", err)
			os.Exit(1)
		}
		exec.Command("ffmpeg",
			"-ss", "00:00:02", "-i", videoCache,
			"-vframes", "1", "-vf", "scale=1920:-1", "-q:v", "2",
			videoFrame, "-y").Run()
		exec.Command("jes-cli", "wallType", "4").Run()
		exec.Command("jes-cli", "wallType", "3").Run()
		if _, err := os.Stat(videoFrame); err == nil {
			applyMatugen(videoFrame, double)
		}
		saveState("video", path, cfg.State.Shader, currentColorScheme)
	} else {
		targetExt := cfg.Settings.StaticType
		fixedPath, err := ensureJPEG(path, false, targetExt)
		if err != nil {
			fmt.Fprintln(os.Stderr, "fixing image failed:", err)
			os.Exit(1)
		}

		out, _ := exec.Command("ffprobe",
			"-v", "error", "-select_streams", "v:0",
			"-show_entries", "stream=width", "-of", "csv=p=0", fixedPath).Output()
		width := 0
		fmt.Sscanf(strings.TrimSpace(string(out)), "%d", &width)

		exec.Command("ffmpeg",
			"-i", fixedPath, "-q:v", "2",
			staticCache, "-y").Run()

		exec.Command("jes-cli", "wallType", "1").Run()
		applyMatugen(staticCache, double)
		saveState("image", path, cfg.State.Shader, currentColorScheme)
	}
}

func cmdSetShader(name string, double bool) {
	cfg := loadConfig()
	exec.Command("jes-cli", "wallType", "2").Run()
	exec.Command("jes-cli", "wallShader", name).Run()

	var imagePath string
	if _, err := os.Stat(staticCache); err == nil {
		imagePath = staticCache
	} else if _, err := os.Stat(videoFrame); err == nil {
		imagePath = videoFrame
	}
	if imagePath != "" {
		applyMatugen(imagePath, double)
	} else {
		fmt.Fprintln(os.Stderr, "[wp] no cached wallpaper found for color scheme generation")
	}

	saveState("shader", cfg.State.Wallpaper, name, currentColorScheme)
}

// reapplyCurrentWithScheme перекрашивает matugen текущей схемой.
// Работает для всех режимов, включая shader (берёт кэшированный кадр).
func reapplyCurrentWithScheme() {
	cfg := loadConfig()
	scheme := currentColorScheme

	var imagePath string
	switch cfg.State.Mode {
	case "image":
		imagePath = staticCache
	case "video":
		imagePath = videoFrame
	case "shader":
		if _, err := os.Stat(staticCache); err == nil {
			imagePath = staticCache
		} else if _, err := os.Stat(videoFrame); err == nil {
			imagePath = videoFrame
		}
	}

	if imagePath == "" {
		fmt.Fprintf(os.Stderr, "[wp] reapply: unknown mode %q, nothing to do\n", cfg.State.Mode)
		return
	}
	if _, err := os.Stat(imagePath); err != nil {
		fmt.Fprintf(os.Stderr, "[wp] reapply: no cached wallpaper found (mode=%s)\n", cfg.State.Mode)
		return
	}
	if err := runMatugen(imagePath, scheme, true); err != nil {
		fmt.Fprintf(os.Stderr, "[wp] reapply: matugen failed: %v\n", err)
	}
}

func cmdSetScheme(scheme string) {
	var newScheme string
	switch scheme {
	case "vibrant":
		newScheme = "scheme-vibrant"
	case "classic":
		newScheme = "scheme-tonal-spot"
	default:
		fmt.Fprintln(os.Stderr, "set-scheme: expected 'vibrant' or 'classic'")
		os.Exit(1)
	}
	cfg := loadConfig()              // сначала читаем конфиг (он перезаписывает currentColorScheme)
	currentColorScheme = newScheme   // потом задаём новую схему
	saveState(cfg.State.Mode, cfg.State.Wallpaper, cfg.State.Shader, newScheme)
	reapplyCurrentWithScheme()       // matugen получит именно новую схему
	fmt.Println("Color scheme set to", newScheme)
}

// ─── Утилиты ─────────────────────────────────────────────────────────────────

func copyFile(src, dst string) error {
	data, err := os.ReadFile(src)
	if err != nil {
		return err
	}
	return os.WriteFile(dst, data, 0644)
}

// ─── Main ─────────────────────────────────────────────────────────────────────

func main() {
	if len(os.Args) < 2 {
		fmt.Fprintln(os.Stderr, "usage: wallpaper-picker <list-tab <tab> [search]|get-state|cache-all|clean-cache|fix-walls|set <path> <bool>|set-shader <name> <bool>|set-scheme <vibrant/classic>>")
		os.Exit(1)
	}

	switch os.Args[1] {
	case "list-tab":
		tab := ""
		if len(os.Args) >= 3 {
			tab = os.Args[2]
		}
		search := ""
		if len(os.Args) >= 4 {
			search = os.Args[3]
		}
		cmdListTab(tab, search)

	case "get-state":
		cmdGetState()

	case "cache-all":
		cmdCacheAll()

	case "clean-cache":
		cmdCleanCache()

	case "fix-walls":
		cmdFixWalls()

	case "set":
		if len(os.Args) < 4 {
			fmt.Fprintln(os.Stderr, "set requires <path> and <bool>")
			os.Exit(1)
		}
		double, err := strconv.ParseBool(os.Args[3])
		if err != nil {
			fmt.Fprintln(os.Stderr, "invalid bool value:", os.Args[3])
			os.Exit(1)
		}
		cmdSet(os.Args[2], double)

	case "set-shader":
		if len(os.Args) < 4 {
			fmt.Fprintln(os.Stderr, "set-shader requires <name> and <bool>")
			os.Exit(1)
		}
		double, err := strconv.ParseBool(os.Args[3])
		if err != nil {
			fmt.Fprintln(os.Stderr, "invalid bool value:", os.Args[3])
			os.Exit(1)
		}
		cmdSetShader(os.Args[2], double)

	case "set-scheme":
		if len(os.Args) < 3 {
			fmt.Fprintln(os.Stderr, "set-scheme requires <vibrant/classic>")
			os.Exit(1)
		}
		cmdSetScheme(os.Args[2])

	default:
		fmt.Fprintln(os.Stderr, "unknown command:", os.Args[1])
		os.Exit(1)
	}
}
