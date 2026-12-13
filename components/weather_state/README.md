# Экспериментальная модель погодного снимка

Компонент обрабатывает погодный профиль Open-Meteo: ограниченная сборка MQTT-фрагментов, разбор JSON, RAM-only snapshot и ревизия, раздельная свежесть текущих условий и суточного прогноза. Он подключён к экспериментальной прошивке. Выбор источника температуры принадлежит серверу; локальный датчик этот компонент не опрашивает.

Владелец объекта `State` должен последовательно вызывать его методы и передавать достоверность часов, монотонное время, локальную дату и проверенное начало следующих местных суток. Сам компонент не подтверждает NTP и не сопоставляет IANA с POSIX TZ. После перезапуска снимок, максимальная ревизия и маркеры истечения утрачиваются; при доверенном времени старый ещё свежий retained может быть принят. При потере соединения вызывающая сторона обязана сбросить незавершённую сборку фрагментов.

`parse_snapshot` проверяет синтаксис и статические ограничения текущего интернет-профиля; перед применением `State::accept` проверяет привязку и порядок ревизий. `State::view` оценивает динамическую свежесть. Приём и отображение прогноза проверены на плате; обработка временных ограничений при неизвестной зоне, восстановление связи и расход памяти требуют дальнейших проверок.

`Session` принимает события только от одного владельца вне сетевых callback, отделяет поколения соединения, откладывает снимок до успешного SUBACK с QoS 1 и сохраняет последний допустимый snapshot при разрыве. Экспериментальный адаптер связывает её с ESP-MQTT; обработка переподключений на устройстве ещё требует проверки.

Проверки на компьютере:

```sh
cmake -S tests/weather-state -B tests/weather-state/build
cmake --build tests/weather-state/build
ctest --test-dir tests/weather-state/build --output-on-failure
cmake -S tests/weather-json -B tests/weather-json/build -DESP_IDF_SOURCE_PATH=/path/to/esp-idf
cmake --build tests/weather-json/build
ctest --test-dir tests/weather-json/build --output-on-failure
cmake -S tests/weather-integration -B tests/weather-integration/build \
  -DESP_IDF_SOURCE_PATH=/path/to/esp-idf -DHANDOFF_DIR=/path/to/handoff
cmake --build tests/weather-integration/build
ctest --test-dir tests/weather-integration/build --output-on-failure
```
