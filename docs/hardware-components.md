# Підключення SampleBridge

Усі вузли мають спільну землю. На схемі Wokwi використано 3V3.1 і GND.1. Не подавати 5 В на вхід ADC. Розрахунковий бюджет нижче стосується аналогів деталей. Симуляція не вимірює струм.

| Вузол | Підключення та режим | Підстава |
|---|---|---|
| STM32C031C6 | HSI 48 МГц, PA2 TX і PA3 RX AF1 USART2 115200 8N1, PA5 LD4. PB8 SCL та PB9 SDA AF6. PA0 ADC1 IN0, PA1 цифровий вхід | [DS13867, с. 32–36](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=32), [UM2953, с. 16, 20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=16), [LD4](https://docs.wokwi.com/parts/board-st-nucleo-c031c6) |
| MPU6050 | VDD і VLOGIC 3,3 В, GND, AD0 низький, INT не потрібний. I²C 100 кГц, 0x68, в HAL передається 0xD0. Для плати підтягнути обидві лінії до 3,3 В. Приклад з 4,7 кОм дає до 0,70 мА на низьку лінію | [InvenSense PS-MPU-6000A, с. 14–15, 33](https://cdn.sparkfun.com/assets/a/4/6/8/e/MPU_6050.pdf#page=14), [модель](https://docs.wokwi.com/parts/wokwi-mpu6050) |
| Регістри MPU | 0x75 WHO_AM_I → 0x68, 0x6B ← 0 для виходу зі сну, 0x1C ← 0 для ±2 g, 0x3F/40 містять Z старшим байтом уперед. Масштаб 16384 відліки/g | [RM-MPU-6000A-00, с. 15, 30, 41, 46](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf#page=30) |
| Потенціометр | Аналог Bourns 3386, код 103, 10 кОм ±10 %. Крайні виводи 3,3 В і GND, повзунок на PA0, 0…3,3 В → 0…4095. При 10 кОм 0,33 мА і 1,09 мВт. Без регістрів | [3386, с. 1](https://bourns.com/docs/product-datasheets/3386.pdf#page=1), [SIG](https://docs.wokwi.com/parts/wokwi-potentiometer) |
| Кнопка | Аналог Omron B3F-G, SPST-NO. 1.l до PA1 з підтягуванням, 2.l до GND. Натискання дає 0. Для фізичного аналога додаткова підтяжка 10 кОм дає 0,33 мА, паспортний брязкіт до 5 мс. Без регістрів | [B3F, с. 3](https://omronfs.omron.com/en_US/ecb/products/pdf/en-b3f.pdf#page=3), [контакти](https://docs.wokwi.com/parts/wokwi-pushbutton) |

За типового споживання IMU 3,8 мА без DMP, двох низьких ліній, затиснутої кнопки й номінального дільника виходить близько 5,87 мА зовнішнього навантаження. Це оцінка без струму самої плати, внутрішніх підтяжок і додаткових світлодіодів модуля. Для такої схеми передбачено живлення від 3V3 Nucleo після USB-ініціалізації ([UM2953, с. 13–14, 20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=13)). Ліміт USB стосується всієї плати.
