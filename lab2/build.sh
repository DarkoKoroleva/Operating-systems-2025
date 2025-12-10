#!/bin/bash

# Очистка предыдущей сборки
if [ -d "build" ]; then
    echo "Удаляю старую сборку..."
    rm -rf build
fi

echo "Проверяю файлы..."
REQUIRED_FILES=("host.cpp" "client.cpp" "conn.cpp"
                "connmq.cpp" "connmq.h"
                "connfifo.cpp" "connfifo.h"
                "connsock.cpp" "connsock.h")

for file in "${REQUIRED_FILES[@]}"; do
    if [ ! -f "$file" ]; then
        echo "Ошибка: файл $file не найден!"
        exit 1
    fi
done

echo "Все необходимые файлы найдены"

mkdir -p build
cd build

echo "Запуск CMake"
cmake .. 2>&1

# Сборка проекта
echo "Сборка проекта..."
make -j$(nproc) 2>&1

echo ""
echo "=== РЕЗУЛЬТАТ ==="
echo "Содержимое папки build:"
ls -la

echo ""
echo "Исполняемые файлы:"
find . -maxdepth 1 -type f -executable -name "host_*" -o -name "client_*" | sort

cd ..