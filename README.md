[![C++ Build and Tests](https://github.com/morykin/rest-p/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/morykin/rest-p/actions/workflows/ci.yml)

# Калькулятор эффективности логистической системы

Учебный модуль C++17 для оценки заказов за один или несколько периодов. Данные относятся к одной группе заказов, сроки исполнения которых уже наступили. Каждый заказ учитывается один раз.

## Сборка и проверка

Нужны CMake (для команд ниже 3.20+), компилятор C++17 и SQLite (Linux: libsqlite3-dev, Windows: winsqlite3.dll или sqlite3.dll).

```sh
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Запуск на Linux: `./build/rest_server`. Для Visual Studio в PowerShell: `.\build\Debug\rest_server.exe`. Откройте frontend/index.html, выберите «Вход в систему» и нажмите «Отправить». Затем выберите «Эффективность логистики» и отправьте пример. Для просмотра результатов откройте «История по своему варианту». Сервер предназначен для локальной демонстрации.

## POST /api/v1.1/works/calc-individual

Заголовки: `Authorization: Bearer <token>` и `Content-Type: application/json`.

```json
{"orders":200,"delivered":190,"otif":180,"transport":30000,"warehouse":12000,"other":3000,"revenue":500000}
```

Все семь полей обязательны. Целые количества: 1 ≤ orders ≤ 1 000 000, 0 ≤ otif ≤ delivered ≤ orders. OTIF — заказы, доставленные одновременно в срок и в полном объёме. Расходы на перевозку, склад и прочие операции неотрицательны, выручка положительна. Каждая сумма в рублях до 10 млрд включительно, до двух знаков после точки. Только обычная десятичная запись без экспоненты, ключи записываются буквально.

```json
{"total_cost":45000.00,"undelivered":10,"delivered_not_otif":10,"delivery_pct":95.00,"otif_pct":90.00,"cost_pct":9.00,"cost_per_delivery":236.84}
```

Сумма затрат делится на число доставленных заказов для определения средней стоимости и на выручку для получения доли затрат в процентах. Обе доли выполнения считаются от всех заказов. При нуле доставок стоимость одной доставки равна null. Некорректные данные дают 400, отсутствие действующего токена — 401. GET /api/v1.1/works/history-individual?limit=10 возвращает последние записи пользователя из общей таблицы works, включая демонстрационные расчёты.

Модуль: [variant_mine.hpp](src/modules/individual/variant_mine.hpp). Проверки T01–T48: [test_variant_mine.cpp](tests/test_variant_mine.cpp). Встроенные 20 проверок сервера доступны через GET /api/v1.1/admin/run-tests для admin и owner.

---
## Сравнение периодов

В веб-клиенте выберите «Сравнение периодов» после входа. Защищённый маршрут
`POST /api/v1.1/works/compare-individual` принимает [пример JSON](examples/periods.json).
Массив periods содержит 2–12 непересекающихся периодов в хронологическом порядке.
Каждый элемент имеет те же поля и ограничения, что и одиночный расчёт.
Два необязательных процента от 0 до 100 задают минимум OTIF (target_otif, по умолчанию 95)
и предельную долю расходов (max_cost_pct, по умолчанию 10).

- **combined** пересчитывает показатели из суммарных исходных данных.
- **periods** содержит отчёты по периодам. В goals указаны минимум заказов
  (округление вверх), допустимые расходы (вниз до копейки), недостающее
  количество заказов и перерасход. Проверки проводятся до округления процентов.
- **best_period** — номер с единицы по максимальному OTIF, затем по минимальной
  доле расходов с точностью до 0,01 процентного пункта. При равенстве выбран первый.
- **periods_meeting_targets** — число периодов, выполнивших обе цели.
- **first_to_last** — разность последних и первых показателей после округления.
  Изменения ставок даны в процентных пунктах, цены в рублях. Без доставок
  хотя бы в одном из этих двух периодов изменение цены равно null.

Для примера в файле общий OTIF равен 94%, расходы составляют 127 000 руб.,
недостаёт шести заказов до 95%. Обе цели выполнены только в третьем периоде.

## Консольная программа и тесты

В [console/logistics.cpp](console/logistics.cpp) используется тот же модуль без HTTP и базы.
Без аргументов программа запрашивает от 1 до 12 периодов. Файл задаёт серию из 2–12 периодов.

```sh
./build/logistics
./build/logistics examples/periods.json
./build/logistics examples/periods.json --json
```

В PowerShell при сборке Visual Studio используйте `.\build\Debug\logistics.exe`.
CTest выполняет 85 проверок: T01–T48 для одиночного расчёта, T49–T84 для
[сравнения](tests/test_series.cpp) и запуск консольной программы с примером.
Встроенные 20 проверок сервера запускаются отдельно.

# Описание проекта (REST-API C++ RBAC)

Проект собирается **без внешних зависимостей** (кроме SQLite) и работает
на Windows, Linux и macOS

[ТЗ для индивидуального выполнения](src/modules/individual/README.md)

---

## Возможности

- **Многопоточность** — `httplib` обрабатывает каждый запрос в отдельном
  потоке из пула.
- **Авторизация через Bearer-токены** — с ограниченным временем жизни
  (TTL Time to Live настраивается).
- **RBAC** — Role-Based Access Control, три роли: `user`, `admin`, `owner`. Доступ к защищённым
  эндпоинтам проверяется.
- **Безопасные пароли** — соль + Secure Hash Algorithm SHA-256. В БД пароли в открытом виде
  не хранятся.
- **SQL-защита** — Structured Query Language, все запросы параметризованы через `?` (нет
  SQL-инъекций).
- **JSON** — JavaScript Object Notation все ответы возвращаются в формате JSON.
- **Единый формат ошибок** — middleware перехватывает исключения и
  стандартизирует ответы.
- **CORS** — Cross-Origin Resource Sharing, браузерные клиенты (fetch/AJAX) работают из коробки.
- **Healthcheck** — `GET /health` для мониторинга.
- **Логирование** — каждый запрос пишется в консоль и в таблицу `logs`.

---

## Структура проекта

```
REST-API/
├── CMakeLists.txt                          Сборка
├── main.cpp                                Точка входа + middleware
├── README.md                               Этот файл
└── src/
    ├── json.hpp                            Сборка JSON-ответов
    ├── crypto.hpp                          SHA-256, пароли, токены
    ├── database.hpp                        Работа с SQLite + конфиг
    │
    ├── routes/
    │   ├── auth.hpp                        8 эндпоинтов авторизации
    │   └── public.hpp                      Счётчики, история, admin-эндпоинты
    │
    ├── modules/
    │   ├── example/
    │   │   └── stats.hpp                   Демо: статистика (как пример)
    │   └── individual/
    │       ├── task.hpp                    Обработчики расчёта и истории
    │       ├── variant_mine.hpp            Логистика
    │       ├── variant_roi.hpp             Пример: ROMI/ROAS
    │       └── README.md                   ТЗ-Инструкция к выполнению
    │
    └── lib/
        ├── httplib.h                       Сторонний HTTP-движок
        └── sqlite_loader.hpp               Загрузчик SQLite
```


---

## Быстрый старт

### Windows (w64devkit)

Проект протестирован с портативным GCC-дистрибутивом
[w64devkit](https://github.com/skeeto/w64devkit/releases).

```powershell
# 1. Убедитесь, что sqlite3.dll лежит рядом с .exe, ИЛИ
#    используется встроенный winsqlite3.dll (Windows 10+).

# 2. Сборка
cd C:\wp\cpp\REST-API
Remove-Item -Recurse -Force CMakeCache.txt, CMakeFiles, build.ninja, .ninja_deps, .ninja_log, cmake_install.cmake -ErrorAction SilentlyContinue
cmake .
cmake --build .

# 3. Запуск
.\rest_server.exe
```

### Linux (Ubuntu/Debian) 
[cmake](https://cmake.org/download/).

```bash
sudo apt update
sudo apt install -y build-essential cmake sqlite3 libsqlite3-dev

cd REST-API
cmake .
cmake --build .
./rest_server
```

### macOS

```bash
xcode-select --install
brew install cmake sqlite

cd REST-API
cmake .
cmake --build .
./rest_server
```

Успешный запуск:

```
=============================================
  Server running on http://localhost:8080
  Healthcheck: http://localhost:8080/health
=============================================
```

### Стартовые пользователи

При первом запуске создаются три аккаунта:

| Логин    | Пароль   | Роль    |
|----------|----------|---------|
| `owner1` | `owner1` | owner   |
| `admin1` | `admin1` | admin   |
| `user1`  | `user1`  | user    |


### Web-коллекция для тестирования и работы: `frontend\index.html`

---

## Безопасность

| Механизм | Реализация |
|----------|-----------|
| Хеширование паролей | Соль + SHA-256 (`<salt>$<hash>`) |
| Генерация токенов | `std::mt19937_64` + `std::random_device` |
| SQL-инъекции | Все запросы параметризованы через `?` |
| JSON-инъекции | Все строки проходят через `jesc()` |
| RBAC | Проверка роли в защищённых эндпоинтах |
| TTL токена | Сессии истекают через `TOKEN_TTL_SECONDS` |
| Многопоточность | Мьютекс `db_lock` на всех запросах к БД |
| Размер запроса | Ограничение 1 МБ в `main.cpp` |

**Для продакшена дополнительно:**
- Использовать PBKDF2/bcrypt/argon2 вместо SHA-256.
- Настроить HTTPS (TLS).
- Разрешить CORS не для `*`, а для конкретных доменов.
- Ограничить rate-limit по IP.

---


## Тестирование

### Проверка SQL-инъекций

```bash
curl -X POST http://localhost:8080/api/v1.1/auth/login \
  -H "Content-Type: application/json" \
  -d '{"username":"'"'"' OR 1=1 --","password":"x"}'
# → 401 Invalid credentials (инъекция не проходит)
```

### Проверка RBAC

```bash
# Логин как обычный user
curl -X POST http://localhost:8080/api/v1.1/auth/login \
  -H "Content-Type: application/json" \
  -d '{"username":"user1","password":"user1"}'

# Попытка получить список пользователей — 403
curl http://localhost:8080/api/v1.1/auth/users \
  -H "Authorization: Bearer <USER_TOKEN>"
```


## Решение проблем

### `sqlite3.dll not found`

**Причина:** Windows не нашла SQLite.
**Решение:**
- Скачайте `sqlite3.dll` с https://www.sqlite.org/download.html
  (раздел **Precompiled Binaries for Windows**).
- Положите рядом с `rest_server.exe`.
- **Или** запустите на Windows 10/11 — подхватится встроенный
  `winsqlite3.dll` из `C:\Windows\System32`.

### `[ERROR] bind: Address already in use`

**Причина:** порт 8080 занят другим процессом.
**Решение:**

```powershell
Get-Process | Where-Object { $_.ProcessName -match "rest_server" }
Stop-Process -Name rest_server -Force
```

Или измените порт в `main.cpp`:

```cpp
svr.listen("0.0.0.0", 8081);
```

### 401 Unauthorized после логина

**Причины:**
1. Токен просрочен (по умолчанию 5 минут).
2. Сервер был перезапущен — таблица `sessions` очищается при старте.
3. В заголовке пропущен `Bearer `.

**Решение:** залогиньтесь заново, скопируйте свежий токен.

### 403 Forbidden на `/auth/users`

**Причина:** у текущего пользователя роль `user`, а не `admin`/`owner`.
**Решение:** залогиньтесь как `admin1` / `admin1`.


### Очистить базу

```powershell
# Остановите сервер, удалите файл, перезапустите
Remove-Item data\rest.db
.\rest_server.exe
```

При следующем запуске схема пересоздастся, стартовые пользователи
появятся снова.

---

## Лицензия

Учебный проект. Сторонние библиотеки:
- [`cpp-httplib`](https://github.com/yhirose/cpp-httplib) — MIT.
- [`SQLite`](https://sqlite.org) — Public Domain.