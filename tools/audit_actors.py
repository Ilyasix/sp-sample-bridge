"""Check production actors, IRQ entry points and driver waits before measuring."""
from pathlib import Path
import re
root=Path('firmware')
app='\n'.join(p.read_text() for p in (root/'App').glob('*.c'))
assert not re.search('xSemaphore|xQueue|vTaskDelay|TaskNotify|EventGroup|xTimer|HAL_Delay',app)
assert not re.search(r'\b(?:xTask|vTask|ulTask|uxTask|xStream|xMessage|pvPortMalloc)',app)
for p in [*root.glob('Platform/*.c'),*root.glob('Devices/*.c')]:
    s=p.read_text()
    assert not re.search(r'PollForConversion|HAL_Delay|HAL_FLASH_Program\(|HAL_UART_Transmit\(|vTaskDelay|xSemaphore|xQueueReceive',s),p
    for isr in re.findall(r'void (?:\w+_IRQHandler|vApplicationTickHook)\(void\)\s*\{.*?\n\}',s,re.S):
        if 'USART2_IRQHandler' in isr:
            assert not re.search(r'Q_NEW|QACTIVE_|xQueue|xTask|vTask',isr)
            assert 'QACTIVE_POST_X_FROM_ISR' in s and 'Q_NEW_X_FROM_ISR' in s
            continue
        assert 'portYIELD_FROM_ISR' in isr and '_FROM_ISR' in isr
        assert all(x.endswith('_FROM_ISR') for x in re.findall(r'\b(Q(?:ACTIVE_|_NEW|TIMEEVT_)\w*)\(',isr))
print('PASS §4.4, driver waits, ISR paths')
print('Q_TRAN including initial:',app.count('Q_TRAN('))
