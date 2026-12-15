# SampleBridge

Ісмаілов Ільяс Донмазович, ІО-31. Потік вимірів прискорення з контрольними мітками й вибірковими підтвердженнями.

- [Вимоги і тести](docs/PRD.md)
- [Піни й електричні межі](docs/hardware-components.md)

У корені виконайте `make clean && make build` з Docker. У VS Code відкрийте корінь і виконайте **Wokwi: Start Simulator**. Для повторного завантаження зупиніть симуляцію і запустіть її знову. Вивід видно у Wokwi Terminal, RFC2217 доступний на localhost:47731. Після Stop аналізатор записує wokwi.vcd. Еталонні записи відокремлені в docs/captures.

ЛР1 виводить частоту SYSCLK, результат ініціалізації ADC та звернення до 0x68. Кожну секунду змінюється PA5. Порівняйте з [першим запуском стенда](docs/captures/lab1/uart.raw).

Основа — [STM32 Hello Wokwi](https://github.com/wokwi/stm32-hello-wokwi) з навчальної заготовки SP-Boilerplate. Ліцензії у LICENSE та firmware/Drivers. Файли ADC взято з [STM32C0 HAL v1.0.1](https://github.com/STMicroelectronics/stm32c0xx-hal-driver/tree/v1.0.1).

## Сенсорний стенд ЛР2

У версії lab2 після запуску перевірте SELF та READ. Натисніть синю кнопку, утримуйте понад 20 мс і змініть положення ручки. Виходи — MARK, частота hz та прискорення z_mg. Значення z_mg дійсне лише з imu=0. Команда `make test` запускає автономні тести. [Результати та осцилограми](docs/lab2-report.md).

## ЛР3. Передавач і приймач

У версії lab3 виконати `make clean && make build REV=d329c1588abd`. Після запуску симуляції під’єднати один приймач `python3 -B tools/partner.py S1 402000 run/S1`. Без приймача видно повтори D і TIMEOUT. Команди вводити окремими рядками. ACK N підтверджує номер, STATUS повертає баланс, PAUSE та RESUME керують новими вибірками, SAVE записує знімок. Діагностика — STATS, DUMP та IMAGE. [Результати](docs/lab3-report.md) і [відтворення сценаріїв](docs/baseline-lab4.md).

## ЛР4. FreeRTOS

У версії lab4 виконати `make clean && make build REV=c05a670e90d6`. Збережено команди циклу, додано TASKS і STACK. Перед запуском дослідів переглянути [вимірювання і позначення](docs/comparison.md) та [опис задач](docs/rtos-design.md). [Звіт](docs/lab4-report.md).

## ЛР5. Активні об’єкти QP/C

Для виміряного варіанта виконати `make clean && make build REV=bd7f71581c1f`, `make test`, `python3 -B tools/audit_actors.py` і `shasum -a 256 -c docs/metrics/lab5/S3/firmware.sha256`. Запустити звичайну схему та ввести STATUS, TASKS, STACK або QSTAT. Для автоматичного досліду спочатку підготувати його схему, тоді запустити симуляцію з одним приймачем за [інструкцією](docs/qp-design.md). У сценаріях sweep і flood можливий аварійний вихід через переповнення черги.

[Результати](docs/lab5-report.md) · [три реалізації](docs/comparison.md) · [звіти PDF](docs/reports)

Використано [QP/C 8.1.6](https://github.com/QuantumLeaps/qpc/tree/1a078e8ff21e36ab7c3a2b98a09e43712f18ec9e) за [GPL-3.0-or-later](firmware/Middlewares/qpc/LICENSES/GPL-3.0-or-later.txt). У дереві є include, src/qf і ports/freertos. Власні ядра QP не використовуються. Виробник пропонує також комерційну ліцензію. Збережено FreeRTOS V11.1.0 з lab4.
