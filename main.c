#include <stddef.h>                     // Defines NULL
#include <stdbool.h>                    // Defines true
#include <stdlib.h>                     // Defines EXIT_FAILURE
#include "definitions.h"                // SYS function prototypes

/* typedef for non-secure callback functions */
typedef void (*funcptr_void) (void) __attribute__((cmse_nonsecure_call));

// *****************************************************************************
// *****************************************************************************
// Section: Main Entry Point
// *****************************************************************************
// *****************************************************************************
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "definitions.h"

char buffer[250];

#define RL 10000.0f

float R0_MQ131 = 20000.0f;
float R0_MQ7   = 20000.0f;
float R0_MQ135 = 20000.0f;

#define DUST_ADC_CHANNEL ADC_POSINPUT_AIN0
#define DUST_LED_PIN PORT_PIN_PA03
#define CO2_ADC_CHANNEL ADC_POSINPUT_AIN2   // PA04


// ? FUNCTION PROTOTYPES (FIX)
uint16_t read_adc_avg(ADC_POSINPUT channel);
float adc_to_voltage(uint16_t val);
float calculate_Rs(float voltage);
float read_dust();
float read_mg811_co2();
void delay_us(int us);
void delay_ms(int ms);


// -------- MG811 --------
float read_mg811_co2()
{
    uint16_t adc = read_adc_avg(CO2_ADC_CHANNEL);
    float voltage = adc_to_voltage(adc);

    // very small signal handling
    float co2 = 400 + voltage * 500.0f;

    if (co2 < 400) co2 = 400;
    if (co2 > 2000) co2 = 2000;

    return co2;
}


// -------- Delay --------
void delay_us(int us)
{
    for (volatile int i = 0; i < us * 10; i++);
}

void delay_ms(int ms)
{
    for (volatile int i = 0; i < ms * 4000; i++);
}


// -------- ADC AVG --------
uint16_t read_adc_avg(ADC_POSINPUT channel)
{
    uint32_t sum = 0;

    for (int i = 0; i < 5; i++)
    {
        ADC_ChannelSelect(channel, ADC_NEGINPUT_AIN0);
        delay_us(50);

        ADC_ConversionStart();
        while (!ADC_ConversionStatusGet());

        sum += ADC_ConversionResultGet();
        delay_us(50);
    }

    return sum / 5;
}


// -------- Voltage --------
float adc_to_voltage(uint16_t val)
{
    return (val * 3.3f) / 4095.0f;
}


// -------- Rs --------
float calculate_Rs(float voltage)
{
    if (voltage < 0.01f)
        voltage = 0.01f;

    return ((3.3f - voltage) / voltage) * RL;
}


// -------- Dust --------
float read_dust()
{
    float sum = 0;

    for (int i = 0; i < 5; i++)
    {
        PORT_PinSet(DUST_LED_PIN);
        delay_us(280);

        uint16_t adc = read_adc_avg(DUST_ADC_CHANNEL);

        delay_us(40);
        PORT_PinClear(DUST_LED_PIN);

        delay_us(100);

        sum += adc_to_voltage(adc);
    }

    float voltage = sum / 5.0f;

    static float baseline = 0;
    if (baseline == 0)
        baseline = voltage;

    baseline = (baseline * 0.99f) + (voltage * 0.01f);

    float dust = (voltage - baseline) * 1000.0f / 0.5f;

    if (dust < 0) dust = 0;
    if (dust > 300) dust = 300;

    return dust;
}


// -------- MAIN --------
int main(void)
{
    SYS_Initialize(NULL);
    ADC_Enable();

    while (1)
    {
        float v1 = adc_to_voltage(read_adc_avg(ADC_POSINPUT_AIN3));
        float ppm1 = pow(10, ((log10(calculate_Rs(v1)/R0_MQ131)-0.8f)/-0.7f));

        float v2 = adc_to_voltage(read_adc_avg(ADC_POSINPUT_AIN4));
        float ppm2 = pow(10, ((log10(calculate_Rs(v2)/R0_MQ7)-0.77f)/-0.47f));

        float v3 = adc_to_voltage(read_adc_avg(ADC_POSINPUT_AIN5));
        float ppm3 = pow(10, ((log10(calculate_Rs(v3)/R0_MQ135)-0.42f)/-0.48f));

        float dust = read_dust();
        float co2 = read_mg811_co2();

        sprintf(buffer,
        "O3: %.2f | CO: %.2f | NH3: %.2f | Dust: %.2f | CO2: %.2f ppm\r\n",
        ppm1, ppm2, ppm3, dust, co2);

        while (SERCOM3_USART_WriteIsBusy());
        SERCOM3_USART_Write((uint8_t*)buffer, strlen(buffer));

        delay_ms(1000);
    }
}