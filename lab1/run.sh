#!/usr/bin/env bash
set -euo pipefail

# === Настройки ===
ROOT="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$ROOT/build"
BIN="$BUILD_DIR/lab1"
CFG="$BUILD_DIR/config.ini"
PID_FILE="/tmp/diskmon.pid"
STATE_FILE="/tmp/diskmon.configpath"
TYPE="Debug"

build() {
    echo "Сборка проекта"
    mkdir -p "$BUILD_DIR"
    cmake -S "$ROOT" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=$TYPE
    cmake --build "$BUILD_DIR" -j
    echo "Сборка завершена"
}

start() {
    echo "Запуск демона..."
    if [[ -f "$PID_FILE" ]]; then
        echo "PID-файл уже существует: $PID_FILE"
        echo "Возможно, демон уже запущен. Используй './run.sh stop' перед запуском."
        exit 1
    fi

    # Если бинаря нет — собрать
    [[ -x "$BIN" ]] || build

    # Убедимся, что есть конфиг
    if [[ ! -f "$CFG" ]]; then
        echo "Конфиг не найден, копирую..."
        cp "$ROOT/config.ini" "$CFG"
    fi

    sudo "$BIN" &

    sleep 2
    if [[ -f "$PID_FILE" ]]; then
      PID=$(cat "$PID_FILE")
      if ps -p "$PID" > /dev/null 2>&1; then
        echo "Демон запущен (PID: $PID)"
      else
        echo "PID-файл есть, но процесс не жив. Смотри логи:"
        sudo journalctl -t diskmon -n 50 --no-pager
        exit 1
      fi
    else
      echo "PID-файл не найден. Смотри логи:"
      sudo journalctl -t diskmon -n 50 --no-pager
      exit 1
    fi

}

stop() {
    if [[ ! -f "$PID_FILE" ]]; then
        echo "Демон не запущен (PID-файл не найден)"
        exit 0
    fi
    PID=$(cat "$PID_FILE")
    echo "Остановка демона (PID=$PID)..."
    sudo kill -TERM "$PID" || true
    sleep 1
    sudo rm -f "$PID_FILE" || true
    echo "Остановлен"
}

reload() {
    if [[ ! -f "$PID_FILE" ]]; then
        echo "Демон не запущен"
        exit 0
    fi
    echo "Перечитываю конфиг..."
    sudo kill -HUP "$(cat "$PID_FILE")"
    echo "Отправлен сигнал SIGHUP"
}

status() {
    if [[ -f "$PID_FILE" ]]; then
        PID=$(cat "$PID_FILE")
        if ps -p "$PID" > /dev/null 2>&1; then
            echo "Демон работает (PID=$PID)"
        else
            echo "PID-файл есть, но процесс не найден"
        fi
    else
        echo "Демон не запущен"
    fi
}

logs() {
    echo "Последние записи журнала:"
    sudo journalctl -t diskmon -n 30 --no-pager || true
}

help() {
    echo "Использование: ./run.sh [команда]"
    echo "Команды:"
    echo "  build   — собрать проект"
    echo "  start   — запустить демона"
    echo "  stop    — остановить демона"
    echo "  reload  — перечитать конфиг (SIGHUP)"
    echo "  status  — проверить состояние"
    echo "  logs    — показать последние логи"
    echo "  help    — показать это сообщение"
}

# === Обработка аргумента ===
CMD="${1:-help}"
case "$CMD" in
    build) build ;;
    start) start ;;
    stop) stop ;;
    reload) reload ;;
    status) status ;;
    logs) logs ;;
    *) help ;;
esac
