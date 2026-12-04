/*
Deals with I²C/TWI between the ATMega328P, PN532 and ESP32.
Some part of this script was AI generated.
*/

#ifndef COMMUNICATION_H
#define COMMUNICATION_H

#define F_CPU 16000000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>
#include <string.h>
#include <util/delay.h>

#define PN532_ADDR  0x24
#define ESP32_ADDR  0x42

#define IRQ_PIN       PD4
#define IRQ_PORT      PORTD
#define IRQ_PORT_PIN  PORTD4
#define IRQ_DDR       DDRD

static volatile uint8_t irq_flag = 0;
static uint8_t target_armed = 0;
static uint8_t last_uid[7] = {0};
static uint8_t last_len = 0;
static uint8_t latest_uid[7] = {0};
static uint8_t latest_uid_len = 0;


static uint8_t twi_wait_twint(void);
static uint8_t twi_start(uint8_t addr);
static void twi_stop(void);
static uint8_t twi_write(uint8_t data);
static uint8_t twi_read(uint8_t ack);
static void pn532_send(const uint8_t *cmd, uint8_t len);
static uint8_t pn532_ack(void);
static uint8_t pn532_arm_target_read(void);
static uint8_t pn532_fetch_uid(uint8_t *uid, uint8_t *uid_len);
static uint8_t uid_same(const uint8_t *a, uint8_t len_a, const uint8_t *b, uint8_t len_b);
static void twi_init(void);
static const uint8_t *poll_pn532(uint8_t *out_len);
static uint8_t identify_uid(void);
static uint8_t esp32_send(const uint8_t *data, uint8_t len);

// Sets the PN532 interrupt flag when IRQ pin PD4 is pulled low.
ISR(PCINT2_vect) {
	if (!(PIND & (1 << IRQ_PIN))) {
		irq_flag = 1;
	}
}

// Waits for a TWI interrupt to indicate that the current transfer completed.
static uint8_t twi_wait_twint(void) {
	uint16_t timeout = 10000;
	while (!(TWCR & (1 << TWINT))) {
		if (--timeout == 0) return 0;
	}
	return 1;
}

// Starts a TWI transfer to the specified device address.
static uint8_t twi_start(uint8_t addr) {
	TWCR = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN);
	if (!twi_wait_twint()) return 0;
	TWDR = addr;
	TWCR = (1 << TWINT) | (1 << TWEN);
	return twi_wait_twint();
}

// Ends the active TWI transfer.
static void twi_stop(void) {
	TWCR = (1 << TWINT) | (1 << TWSTO) | (1 << TWEN);
}

// Writes one byte over TWI and returns whether the transfer completed.
static uint8_t twi_write(uint8_t data) {
	TWDR = data;
	TWCR = (1 << TWINT) | (1 << TWEN);
	return twi_wait_twint();
}

// Reads one byte over TWI, optionally acknowledging it.
static uint8_t twi_read(uint8_t ack) {
	TWCR = (1 << TWINT) | (1 << TWEN) | (ack ? (1 << TWEA) : 0);
	if (!twi_wait_twint()) return 0;
	return TWDR;
}

// Sends a framed PN532 command packet over TWI.
static void pn532_send(const uint8_t *cmd, uint8_t len) {
	uint8_t dcs = 0;
	if (!twi_start(PN532_ADDR << 1)) {
		twi_stop();
		return;
	}
	twi_write(0x00); twi_write(0x00); twi_write(0xFF);
	twi_write(len);
	twi_write((uint8_t)(~len + 1));
	for (uint8_t i = 0; i < len; i++) {
		twi_write(cmd[i]);
		dcs += cmd[i];
	}
	twi_write((uint8_t)(~dcs + 1));
	twi_write(0x00);
	twi_stop();
}

// Reads the PN532 response and verifies the acknowledgment frame.
static uint8_t pn532_ack(void) {
	_delay_ms(10);
	if (!twi_start((PN532_ADDR << 1) | 1)) {
		twi_stop();
		return 0;
	}
	uint8_t b[7];
	for (uint8_t i = 0; i < 7; i++) b[i] = twi_read(i < 6);
	twi_stop();

	const uint8_t exp[6] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00};
	for (uint8_t i = 0; i < 6; i++) {
		if (b[i + 1] != exp[i]) return 0;
	}
	return 1;
}

// Arms the PN532 for passive target detection.
static uint8_t pn532_arm_target_read(void) {
	const uint8_t cmd[4] = {0xD4, 0x4A, 0x01, 0x00};
	irq_flag = 0;
	pn532_send(cmd, 4);
	return pn532_ack();
}

// Fetches and validates a UID from the PN532 response.
static uint8_t pn532_fetch_uid(uint8_t *uid, uint8_t *uid_len) {
	uint8_t st = 0, retries = 20;
	while (retries--) {
		if (!twi_start((PN532_ADDR << 1) | 1)) {
			twi_stop();
			return 0;
		}
		st = twi_read(1);
		if (st == 0x01) break;
		twi_stop();
		_delay_ms(5);
	}
	if (st != 0x01) return 0;

	uint8_t r[18];
	for (uint8_t i = 0; i < 18; i++) r[i] = twi_read(i < 17);
	twi_stop();
	irq_flag = 0;

	if (r[0] == 0x00 && r[1] == 0x00 && r[2] == 0xFF &&
	    (uint8_t)(r[3] + r[4]) == 0 && r[5] == 0xD5 && r[6] == 0x4B && r[7] > 0) {
		*uid_len = (r[12] > 7) ? 7 : r[12];
		for (uint8_t i = 0; i < *uid_len; i++) uid[i] = r[13 + i];
		return 1;
	}
	return 0;
}

// Compares two UIDs and reports whether they contain the same bytes.
static uint8_t uid_same(const uint8_t *a, uint8_t len_a, const uint8_t *b, uint8_t len_b) {
	if (len_a != len_b) return 0;
	for (uint8_t i = 0; i < len_a; i++) {
		if (a[i] != b[i]) return 0;
	}
	return 1;
}

// Configures TWI, PN532 interrupt input, and PN532 SAM mode.
static void twi_init(void) {
	TWBR = (uint8_t)(((F_CPU / 100000UL) - 16) / 2);
	PORTC |= (1 << PORTC4) | (1 << PORTC5);

	IRQ_DDR &= ~(1 << IRQ_PIN);
	IRQ_PORT |= (1 << IRQ_PORT_PIN);

	PCICR |= (1 << PCIE2);     // Enable Pin Change Interrupt 2 (Port D)
	PCMSK2 |= (1 << PCINT20);  // Unmask PCINT20 (PD4)

	const uint8_t sam[5] = {0xD4, 0x14, 0x01, 0x14, 0x01};
	pn532_send(sam, 5);
	(void)pn532_ack();
}



// Polls the PN532 and returns a newly detected UID.
static const uint8_t *poll_pn532(uint8_t *out_len) {
	if (!target_armed) {
		if (pn532_arm_target_read()) {
			target_armed = 1;
		}
	} else if (irq_flag) {
		uint8_t uid[7], len = 0;
		target_armed = 0;
		if (pn532_fetch_uid(uid, &len) && !uid_same(last_uid, last_len, uid, len)) {
			memcpy(last_uid, uid, len);
			last_len = len;
			memcpy(latest_uid, uid, len);
			latest_uid_len = len;
			if (out_len) *out_len = len;
			return latest_uid;
		}
	}
	if (out_len) *out_len = 0;
	return NULL;
}

// Returns the first byte of the most recently detected UID.
static uint8_t identify_uid(void) {
	if (latest_uid_len == 0) return 0;
	return latest_uid[0];
}

// Sends a byte array to the ESP32 over TWI.
static uint8_t esp32_send(const uint8_t *data, uint8_t len) {
	if (!twi_start(ESP32_ADDR << 1)) {
		twi_stop();
		return 0;
	}
	for (uint8_t i = 0; i < len; i++) {
		if (!twi_write(data[i])) {
			twi_stop();
			return 0;
		}
	}
	twi_stop();
	return 1;
}

#endif