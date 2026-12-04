#ifndef ADC_H_
#define ADC_H_

/*
ADC init and read values 
*/


#define F_CPU 16000000UL
#include <avr/io.h>
#include <avr/interrupt.h>


// number of samples to take the average from
#define ADC_SAMPLES 8U


void adc_init(void);
uint16_t adc_read(void);
uint16_t adc_read_smoothed(void);


// Initialize ADC on ADC0 (PC0)
void adc_init(void) {
	// Select AVcc with external capacitor at AREF pin (REFS0 = 1, REFS1 = 0)
	// Select ADC0 channel
	ADMUX = (1 << REFS0);

	// Enable ADC (ADEN = 1) and set Prescaler = 128 (16 MHz / 128 = 125 kHz)
	ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);
}

// Read 10-bit value from ADC0
uint16_t adc_read(void) {
	// Start conversion
	ADCSRA |= (1 << ADSC);

	// Wait until conversion completes (ADSC clears to 0)
	while (ADCSRA & (1 << ADSC));

	// Return combined 10-bit result (ADC = ADCL | (ADCH << 8))
	return ADC;
}


// take average value for better read
uint16_t adc_read_smoothed(void) {
	uint32_t sum = 0;
	for (uint8_t i = 0; i < ADC_SAMPLES; i++) {
		sum += adc_read();
	}
	return (uint16_t)(sum / ADC_SAMPLES);
}


#endif /* ADC_H_ */