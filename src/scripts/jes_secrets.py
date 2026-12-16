#!/usr/bin/env python3
"""Read or enroll local JES credentials without copying them into settings."""
import argparse
import getpass
import os
from pathlib import Path
import re
import stat
import shutil
import subprocess
import tomllib
import sys
import tempfile


def directory():
    return Path.home() / ".config" / "JES" / "secrets"


def name_arg(name):
    if not re.fullmatch(r"[a-z0-9][a-z0-9_-]*\.[a-z0-9][a-z0-9_-]*", name):
        raise argparse.ArgumentTypeError("Use a name in the form scope.key.")
    return name


def check_private(info):
    if info.st_uid != os.getuid() or info.st_mode & 0o077:
        raise PermissionError("Хранилище и его файлы должны принадлежать вам и быть закрыты для остальных.")


def open_directory():
    fd = os.open(directory(), os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        check_private(os.fstat(fd))
        return fd
    except Exception:
        os.close(fd)
        raise


def read_file_secret(name):
    name = name_arg(name)
    fd = open_directory()
    try:
        key_fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=fd)
        with os.fdopen(key_fd, "rb") as stream:
            info = os.fstat(stream.fileno())
            check_private(info)
            if not stat.S_ISREG(info.st_mode):
                raise ValueError("Ожидался обычный файл ключа.")
            data = stream.read(4097)
        if len(data) > 4096:
            raise ValueError("Ключ слишком длинный.")
        key = data.decode("utf-8").strip()
        if not key or any(c in key for c in ("\r", "\n", "\0")):
            raise ValueError("Ожидался непустой однострочный ключ.")
        return key
    finally:
        os.close(fd)


class SecretError(Exception):
    pass


def configuration():
    path = directory().parent / "config.toml"
    try:
        with path.open("rb") as stream:
            config = tomllib.load(stream)
            entries = config.get("secrets", {})
            keys = config.get("keys", {})
            if not isinstance(entries, dict) or not isinstance(keys, dict):
                raise SecretError("В config.toml ожидается таблица [keys] или [secrets].")
            entries = {**entries, **keys}
    except (OSError, ValueError):
        raise SecretError("Не удалось прочитать config.toml.") from None
    if not isinstance(entries, dict):
        raise SecretError("В config.toml ожидается таблица [keys] или [secrets].")
    return entries


def reference(name, entry):
    if not isinstance(entry, dict) or not isinstance(entry.get("ref"), str):
        raise SecretError(f"{name}: ожидается строковое поле ref.")
    if set(entry) - {"ref", "allow_unencrypted"}:
        raise SecretError(f"{name}: неизвестное поле в секции.")
    backend, _, key = entry["ref"].partition(":")
    if backend not in ("tpm2", "file", "legacy-file"):
        raise SecretError(f"{name}: неизвестный тип хранилища.")
    if backend == "file" and entry.get("allow_unencrypted") is not True:
        raise SecretError(f"{name}: file: требует allow_unencrypted = true.")
    if backend != "file" and "allow_unencrypted" in entry:
        raise SecretError(f"{name}: allow_unencrypted применяется только к file:.")
    try:
        name_arg(key)
    except argparse.ArgumentTypeError:
        raise SecretError(f"{name}: некорректный идентификатор записи.") from None
    return backend, key


def resolve(name):
    if not re.fullmatch(r"[a-z0-9][a-z0-9_-]*", name):
        raise SecretError("Ожидается имя ссылки, например openweather.")
    entries = configuration()
    if name not in entries:
        raise SecretError(f"{name}: ссылка не задана в config.toml.")
    return reference(name, entries[name])


def checked_path(name):
    fd = open_directory()
    try:
        info = os.stat(name, dir_fd=fd, follow_symlinks=False)
        check_private(info)
        if not stat.S_ISREG(info.st_mode):
            raise SecretError("Ожидался обычный файл в хранилище.")
    finally:
        os.close(fd)
    return directory() / name


def tpm_tools():
    if not shutil.which("age") or not shutil.which("age-plugin-tpm"):
        raise SecretError("Установите age и age-plugin-tpm.")
    if not any(os.access(dev, os.R_OK | os.W_OK) for dev in ("/dev/tpmrm0", "/dev/tpm0")):
        raise SecretError("TPM2 недоступен этому пользователю.")


def tool_output(command, data=None):
    env = os.environ.copy()
    env.pop("AGE_TPM_PIN", None)
    try:
        proc = subprocess.run(
            command, input=data, capture_output=True, timeout=8,
            env=env, start_new_session=True, check=False,
        )
    except (OSError, subprocess.SubprocessError):
        raise SecretError("Операция age/TPM2 недоступна.") from None
    if proc.returncode != 0:
        raise SecretError("Операция age/TPM2 не выполнена.")
    return proc.stdout


IDENTITY = "tpm2.identity"


def write_private(name, data, *, replace=True):
    folder = directory()
    folder.mkdir(mode=0o700, exist_ok=True)
    fd = open_directory()
    try:
        with tempfile.NamedTemporaryFile(dir=folder, prefix=".key-", delete=False) as stream:
            temporary = Path(stream.name)
            try:
                stream.write(data)
                stream.flush()
                os.fsync(stream.fileno())
                if replace:
                    os.replace(temporary.name, name, src_dir_fd=fd, dst_dir_fd=fd)
                else:
                    os.link(temporary.name, name, src_dir_fd=fd, dst_dir_fd=fd)
            finally:
                temporary.unlink(missing_ok=True)
    finally:
        os.close(fd)


def init_tpm2():
    tpm_tools()
    if os.path.lexists(directory() / IDENTITY):
        raise SecretError("Идентификатор TPM2 уже существует.")
    output = tool_output(["age-plugin-tpm", "--generate", "-o", "-"], b"")
    if b"AGE-PLUGIN-TPM-" not in output:
        raise SecretError("Не удалось создать идентификатор TPM2.")
    write_private(IDENTITY, output, replace=False)


def checked_tpm_files(key):
    tpm_tools()
    try:
        identity = checked_path(IDENTITY)
    except FileNotFoundError:
        raise SecretError("Выполните jes_secrets.py init-tpm2.") from None
    return identity, checked_path(f"{key}.age")


def read_secret(name):
    backend, key = resolve(name)
    if backend in ("file", "legacy-file"):
        return read_file_secret(key)
    identity, encrypted = checked_tpm_files(key)
    data = tool_output(["age", "--decrypt", "-i", str(identity), str(encrypted)], b"")
    return validate_key(data)


def validate_key(data):
    value = data.decode("utf-8").strip()
    if len(data) > 4096 or not value or any(c in value for c in ("\r", "\n", "\0")):
        raise SecretError("Ожидается непустой однострочный ключ до 4096 байт.")
    return value


def store_secret(name, raw):
    backend, key = resolve(name)
    if backend == "legacy-file":
        raise SecretError("Режим legacy-file предназначен только для чтения старой записи.")
    value = validate_key(raw.encode("utf-8"))
    if backend == "file":
        write_private(key, value.encode("utf-8"))
        return
    tpm_tools()
    try:
        identity = checked_path(IDENTITY)
    except FileNotFoundError:
        raise SecretError("Выполните jes_secrets.py init-tpm2.") from None
    recipient = tool_output(["age-plugin-tpm", "-y", str(identity)], b"").strip().decode("ascii")
    if not re.fullmatch(r"age1tag1[a-z0-9]+", recipient):
        raise SecretError("Некорректный получатель TPM2.")
    encrypted = tool_output(["age", "-r", recipient], value.encode("utf-8"))
    if not encrypted.startswith(b"age-encryption.org/v1\n"):
        raise SecretError("Не удалось получить зашифрованную запись age.")
    write_private(f"{key}.age", encrypted)


def status(name):
    backend, key = resolve(name)
    if backend in ("file", "legacy-file"):
        checked_path(key)
        return ("настроен (файл 0600 без шифрования)" if backend == "file"
                else "настроен (старый файл 0600 без шифрования)")
    checked_tpm_files(key)
    return "запись TPM2 присутствует"


def status_text(name):
    try:
        return status(name)
    except FileNotFoundError:
        return "ключ ещё не добавлен"
    except SecretError as error:
        return str(error)
    except (OSError, ValueError):
        return "хранилище недоступно или имеет небезопасные права"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("set", "has", "read", "status", "init-tpm2"))
    parser.add_argument("name", nargs="?")
    args = parser.parse_args()
    if args.command in ("set", "has", "read") and not args.name:
        parser.error("Укажите имя секции secrets.")
    if args.command == "init-tpm2" and args.name:
        parser.error("init-tpm2 не принимает имя ключа.")

    try:
        if args.command == "init-tpm2":
            init_tpm2()
            print("Идентификатор TPM2 создан.")
        elif args.command == "status":
            for name in [args.name] if args.name else sorted(configuration()):
                if not re.fullmatch(r"[a-z0-9][a-z0-9_-]*", name):
                    continue
                print(f"{name}: {status_text(name)}")
        elif args.command == "set":
            if not sys.stdin.isatty() or not sys.stderr.isatty():
                parser.error("Добавляйте ключ через интерактивный терминал.")
            backend, _ = resolve(args.name)
            if backend == "legacy-file":
                raise SecretError("Режим legacy-file предназначен только для чтения старой записи.")
            if backend == "tpm2":
                tpm_tools()
            prompt = ("Ключ для хранения без шифрования (ввод скрыт): "
                      if backend == "file" else "Ключ (ввод скрыт): ")
            store_secret(args.name, getpass.getpass(prompt))
            print("Ключ сохранён без шифрования в файле 0600." if backend == "file"
                  else "Ключ сохранён зашифрованным.")
        elif args.command == "has":
            status(args.name)
        else:
            if sys.stdout.isatty():
                parser.error("read предназначен только для закрытого канала потребителя.")
            sys.stdout.write(read_secret(args.name))
    except (OSError, ValueError, EOFError, SecretError) as error:
        if args.command in ("set", "status", "init-tpm2"):
            message = str(error) if isinstance(error, SecretError) else "Хранилище недоступно или ключ некорректен."
            print(message, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
