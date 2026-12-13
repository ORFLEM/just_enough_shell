# Bash completion for jes-cli. Keep command names in sync with --help at runtime.
_jes_cli_completion() {
    local cur="${COMP_WORDS[COMP_CWORD]:-}" line
    local -a candidates=()
    COMPREPLY=()
    (( COMP_CWORD > 0 )) || return 0
    local output
    if output=$(command "${COMP_WORDS[0]}" __complete "${COMP_WORDS[@]:1:$(( COMP_CWORD - 1 ))}" "$cur" 2>/dev/null); then
        [[ -z "$output" ]] || mapfile -t COMPREPLY <<< "$output"
        return 0
    fi
    # Keep basic completion working until the updated jes-cli is installed.
    if (( COMP_CWORD == 1 )); then
        while IFS= read -r line; do
            if [[ $line =~ ^[[:space:]][[:space:]]([[:alpha:]][[:alnum:]-]*)[[:space:]] ]]; then
                candidates+=("${BASH_REMATCH[1]}")
            fi
        done < <(command "${COMP_WORDS[0]}" --help 2>/dev/null)
        candidates+=(-h --help -v --version)
    elif (( COMP_CWORD == 2 )); then
        case "${COMP_WORDS[1]}" in
            start-daemon|coreaura-start) candidates=(-l --log) ;;
            getPlugin) candidates=(--json) ;;
            pluginBuild) candidates=(--force) ;;
            lockPreview) candidates=(aod edit) ;;
        esac
    fi
    local candidate
    for candidate in "${candidates[@]}"; do
        [[ $candidate == "$cur"* ]] && COMPREPLY+=("$candidate")
    done
    return 0
}
# Quote plugin names as one argument without treating them as filesystem paths.
complete -o fullquote -F _jes_cli_completion jes-cli 2>/dev/null ||
    complete -o filenames -F _jes_cli_completion jes-cli
