# Интеграция варианта 71 с учебным REST-сервером

Текущий репозиторий представляет собой проверенный самостоятельный стенд. Ниже описана ручная интеграция в оригинальный проект; её полная сборка и системные тесты пока не подтверждены.

1. Получите копию исходного сервера:

```bash
git clone https://github.com/mal-corp/rest-c.git rest-c-bdds
cd rest-c-bdds
git checkout ecd9a1734ce8bc9ba4f27c028f2a1679d1aed6f4
```

2. Из репозитория курсовой скопируйте `src/modules/individual/variant_mine.hpp` и `variant_tests.hpp` в одноимённую папку исходного сервера. Сохраните исходный `task.hpp` вне дерева сборки и замените его файлом `integration/task.hpp` из курсовой.
3. В исходном `main.cpp` в начале обработчика `set_error_handler` добавьте `if (!res.body.empty()) return;`, чтобы сохранялись тексты ошибок валидации. Для локального запуска используйте `svr.listen("127.0.0.1", 8080)`. Чтобы открывать интерфейс через сервер, перед запуском добавьте `svr.set_mount_point("/", "./frontend");`.
4. В исходном CMakeLists.txt после find_package(SQLite3 REQUIRED) выберите существующую цель:

```cmake
if(TARGET SQLite3::SQLite3)
    target_link_libraries(rest_server PRIVATE SQLite3::SQLite3)
else()
    target_link_libraries(rest_server PRIVATE SQLite::SQLite3)
endif()
```

5. В `frontend/index.html` замените тело пресета calc-ind на следующие поля:

```json
{"operating_inflows":500000,"operating_outflows":300000,"investing_inflows":200000,"investing_outflows":100000,"opening_balance":50000}
```

Добавьте кнопку и пресет GET /api/v1.1/admin/run-tests-individual (для admin/owner).
6. Соберите исходный сервер: `cmake -S . -B build`, затем `cmake --build build --config Release`. Запускайте из корня проекта. Проверьте через браузер и curl вход, расчёт, историю, невалидные данные, коды 401/403 и блок из 20 автотестов. Отдельно проверьте все общесистемные эндпоинты и RBAC по ТЗ преподавателя.

Для сборки и ручной интеграции не требуется дополнительный язык программирования. Контрольные примеры пересчитаны по формулам, описанным в основном README; согласование расхождения с заданием остаётся необходимым.
