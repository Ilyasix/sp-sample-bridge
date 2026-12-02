#include "inputs.h"

ADC_HandleTypeDef rate_adc;

HAL_StatusTypeDef inputs_init(void)
{
    wire_init();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_ADC_CLK_ENABLE();
    GPIO_InitTypeDef probe = {.Pin=GPIO_PIN_8|GPIO_PIN_9, .Mode=GPIO_MODE_OUTPUT_PP};
    HAL_GPIO_Init(GPIOA,&probe);
    GPIO_InitTypeDef pot = {.Pin = GPIO_PIN_0, .Mode = GPIO_MODE_ANALOG};
    GPIO_InitTypeDef mark = {.Pin = GPIO_PIN_1, .Mode = GPIO_MODE_INPUT, .Pull = GPIO_PULLUP};
    HAL_GPIO_Init(GPIOA, &pot);
    HAL_GPIO_Init(GPIOA, &mark);
    rate_adc.Instance = ADC1;
    rate_adc.Init = (ADC_InitTypeDef){
        .ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4,
        .Resolution = ADC_RESOLUTION_12B,
        .DataAlign = ADC_DATAALIGN_RIGHT,
        .ScanConvMode = ADC_SCAN_DIRECTION_FORWARD,
        .EOCSelection = ADC_EOC_SINGLE_CONV,
        .NbrOfConversion = 1,
        .ExternalTrigConv = ADC_SOFTWARE_START,
        .Overrun = ADC_OVR_DATA_OVERWRITTEN,
        .SamplingTimeCommon1 = ADC_SAMPLETIME_79CYCLES_5,
        .SamplingTimeCommon2 = ADC_SAMPLETIME_79CYCLES_5
    };
    HAL_StatusTypeDef rc = HAL_ADC_Init(&rate_adc);
    if (rc != HAL_OK) return rc;
    ADC_ChannelConfTypeDef knob = {.Channel = ADC_CHANNEL_0,
        .Rank = ADC_RANK_CHANNEL_NUMBER, .SamplingTime = ADC_SAMPLINGTIME_COMMON_1};
    return HAL_ADC_ConfigChannel(&rate_adc, &knob);
}

unsigned knob(void)
{
    unsigned code=4096;
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_8,GPIO_PIN_SET);
    if (HAL_ADC_Start(&rate_adc)==HAL_OK &&
        HAL_ADC_PollForConversion(&rate_adc,2)==HAL_OK) code=HAL_ADC_GetValue(&rate_adc);
    HAL_ADC_Stop(&rate_adc);
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_8,GPIO_PIN_RESET);
    return code;
}

int button(void) { return HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==GPIO_PIN_RESET; }
