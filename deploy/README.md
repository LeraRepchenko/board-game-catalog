# Сборка и deploy

## Windows

```bat
deploy\deploy_windows.bat
```

Скрипт собирает проект через CMake, копирует `BoardGameCatalog.exe` в `dist/`
и запускает `windeployqt --release --compiler-runtime`.

## Linux

```bash
chmod +x deploy/deploy_linux.sh
./deploy/deploy_linux.sh
```

Если установлен `linuxdeployqt`, скрипт дополнительно соберёт AppImage.
Иначе бинарник останется в `dist/`; зависимости Qt нужно подготовить вручную.

## Проверка дистрибутива

1. Скопировать каталог `dist/` на машину без установленного Qt.
2. Запустить `BoardGameCatalog.exe` (Windows) или `BoardGameCatalog` (Linux).
3. Проверить создание базы, вкладки «Погода», «Сеть» и работу с файлами.
