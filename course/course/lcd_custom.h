#ifndef LCD_CUSTOM_H_
#define LCD_CUSTOM_H_

#define F_CPU 16000000UL

// pins not used (4 bits mode), just there to use lcd.h library
#define D0 eS_PORTA0
#define D1 eS_PORTA1
#define D2 eS_PORTA2
#define D3 eS_PORTA3

// actual used pins
#define D4 eS_PORTD3
#define D5 eS_PORTD2
#define D6 eS_PORTD1
#define D7 eS_PORTD0
#define RS eS_PORTB4
#define EN eS_PORTB3

#include <avr/io.h>
#include <util/delay.h>
#include <string.h>
#include "lcd.h"

static inline void lcd_init(void);
static inline void print_message(const char *a);



// init lcd
static inline void lcd_init(void) {
	DDRD |= (1 << DDD0) | (1 << DDD1) | (1 << DDD2) | (1 << DDD3);
	DDRB |= (1 << DDB3) | (1 << DDB4);
	Lcd4_Init();
}

// reset lcd screen and print new message
static inline void print_message(const char *a) {
	Lcd4_Clear();
	Lcd4_Set_Cursor(1, 0);
	Lcd4_Write_String((char *)a);
}

#endif /* LCD_CUSTOM_H_ */