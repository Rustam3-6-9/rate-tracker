# Приложение для отслеживания курсов валют/криптовалют в реальном времени

Состоит из двух процессов:
- Сервер - консольное приложение, опрашивает внешние API (ЦБ РФ, CoinGecko), временно хранит данные, обслуживает клиентов по TCP.
- Клиент - графическое приложение, отображает курсы в таблице, позволяет конвертировать валюты и просматривать историю изменения курса на графике.

---
## Требования

- Qt 6 (модули: Core, Network, Widgets, Test)
- CMake 3.21+
- Компилятор с поддержкой C++17 (MinGW / GCC / Clang)

---
## Сборка и запуск

Клонирование репозитория:

```
git clone https://github.com/Rustam3-6-9/rate-tracker.git
```

Через терминал Qt:

```
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Запуск в двух терминалах (из папки build):

1) Сервер:

```
server.exe
```

Опционально с указанием порта:

```
server.exe --port 9001
```

2) Клиент:

```
client.exe
```

В клиенте указать порт и нажать Connect для подключения к серверу.

---
## Тестирование

```
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Измерение покрытия кода:

```
cmake -S . -B build-cov -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug -DCOVERAGE=ON
cmake --build build-cov -j
ctest --test-dir build-cov --output-on-failure
gcovr --root . --filter common --filter server --filter client --exclude tests --exclude-throw-branches --exclude-unreachable-branches --html-details build-cov/coverage.html --print-summary build-cov
```

Отчёт генерируется в build-cov/coverage.html. Последняя проверка (TOTAL):
- 742 lines
- 660 exec
- 88% cover

---
## Структура проекта

```
rate-tracker/
----CMakeLists.txt - конфигурация сборки
----README.md
----.gitignore
----common/
--------Protocol.h / Protocol.cpp - обработка сообщений
----server/
--------RateApi.h / RateApi.cpp - запросы к внешним API, обработка ответов
--------Server.h / Server.cpp - обслуживание клиентов, обработка команд
--------main.cpp - точка входа сервера
----client/
--------Client.h / Client.cpp - TCP-соединение с сервером, отправка запросов
--------MainWindow.h / MainWindow.cpp - визуальный интерфейс клиента
--------main.cpp - точка входа клиента
----tests/
--------test_all.h / test_all.cpp - тесты
```


