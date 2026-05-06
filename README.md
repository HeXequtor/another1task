## TestQuest (C++17, CMake, UDP/IP)

Консольный клиент/сервер.

### Сборка
```bash
cd TestQuest
cmake -S . -B build
cmake --build build -j
```

### Запуск сервера
```bash
./build/testquest_server --listen-ip 0.0.0.0 --listen-port 9000 --limits limits.json
```

### Запуск клиента
```bash
./build/testquest_client --server-ip 127.0.0.1 --server-port 9000 --local-port 10000
```

Клиент один раз читает значения с консоли, отправляет UDP-пакет и выводит полученный от сервера флаг корректности.

## Qt GUI (доп. задания)

В `CMakeLists.txt` GUI-цели собираются автоматически, если найдена `Qt5` с компонентами `Widgets` и `Network`:
- `testquest_gui_client`
- `testquest_gui_server`

Проверка наличия GUI-целей:
```bash
cmake -S . -B build
cmake --build build -j
```

Запуск GUI-клиента:
```bash
./build/testquest_gui_client
```

Запуск GUI-сервера:
```bash
./build/testquest_gui_server
```

GUI-клиент отправляет данные на сервер каждые 1 секунду (1 Гц) после нажатия Start.
GUI-сервер показывает список клиентов и число ошибок, отсортированное по убыванию ошибок.

