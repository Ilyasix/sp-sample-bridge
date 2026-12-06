# SampleBridge без ОС

[Звіт](reports/СП_Лаб3_Ісмаілов_ІО-31.pdf) · [Розклад](tasks.md) · [Обмеження](limitations.md) · [Базова лінія](baseline-lab4.md)

Для 40 імпульсів по 180 мс під час DUMP вихід змінився 29 разів. Реакція займала від 155,332 до 179,953 мс. Коли утримання збільшили до 300 мс, реакцію отримали 40 разів, максимум 197,725 мс. Довге утримання усуває пропуски у цьому досліді, але не затримку.

| Перевірка | Первинні дані | Висновок |
|---|---|---|
| FR-01, FR-04, FR-10 | [S3](metrics/lab3/S3/uart.raw) | 2201 = 1178 ACK + 280 TIMEOUT + 741 FULL + 2 місця. CRC перевірено для 2418 передач |
| FR-02 | [rate](metrics/lab3/rate/rate.result.json), [S3](metrics/lab3/S3/S3.result.json) | Зміна до 213,700 мс. У S3 пропущено 80 запусків |
| FR-03 | [S3](captures/lab3/S3.vcd), [hold](captures/lab3/hold.vcd), [merge](metrics/lab3/merge/uart.raw) | Строк 50 мс порушено. Під час паузи є облік об’єднань |
| FR-05, FR-06 | [edge](metrics/lab3/edge/uart.raw), [S3](metrics/lab3/S3/uart.raw) | Номери не підміняються. Від LF до обробки ACK до 192,376 мс, повтор до 330 мс |
| FR-07 | [fault](captures/lab3/fault.vcd) | 32 відновлення до 117,036 мс після звільнення SDA |
| FR-08 | [sweep](metrics/lab3/sweep/sweep.result.json), [flood](metrics/lab3/flood/flood.result.json) | Без DUMP перше перевищення 100 мс на 16 STATUS, із DUMP вже на одному |
| FR-09 | [reset](metrics/lab3/reset/uart.raw) | Після часткового запису №3 знайдено другий знімок. Завантаження 4,656 мс |

[Годинний потік S2](metrics/lab3/S2/S2.result.json) містить 36021 підтвердження без завершень за таймаутом та FULL. Приймач незалежно перевірив CRC 12 знімків і 36024 передач, з них три повторні.
