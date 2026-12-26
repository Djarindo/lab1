#define F_CPU 11059200UL
#include <avr/io.h>
#include <util/delay.h>
// ћассив масок дл€ цифр 0-9 (вз€ли из таблицы 3.2 и дописали 7, 8, 9)
const uint8_t seg_codes[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
// ‘ункци€ из методички, выдергивает цифру из числа по номеру позиции m
uint8_t digit (uint16_t d, uint8_t m) {
	uint8_t i = 5, a;
	while(i) {
		a = d % 10;
		if(i-- == m) break;
		d /= 10;
	}
	return a;
}
int main(void) {
	DDRA = 0xFF;  // ѕорт ј на выход Ч рулим защелками индикаторов (PA1-PA5)
	DDRC = 0xFF;  // ѕорт — на выход Ч кидаем маску цифры в сегменты (a-g)
	PORTA = 0x00;
	PORTC = 0x00;

	while(1) {
		uint16_t current_x = 4; // —тарт прогрессии  (x0 = 4)
		for (uint8_t count = 0; count < 20; count++) { // —читаем ровно 20 чисел
			// –азрезаем наше число на 5 отдельных цифр
			uint8_t d1 = digit(current_x, 1);
			uint8_t d2 = digit(current_x, 2);
			uint8_t d3 = digit(current_x, 3);
			uint8_t d4 = digit(current_x, 4);
			uint8_t d5 = digit(current_x, 5);

			// Ёкран 1 (PA1): если число меньше 10000, шлем пустоту (0x00), иначе код цифры
			if (current_x < 10000) PORTC = 0x00; else PORTC = seg_codes[d1];
			PORTA = 0x02; _delay_us(1); PORTA = 0x00; // ќткрыли-закрыли защелку PA1
			// Ёкран 2 (PA2): если меньше 1000 Ч гасим, иначе рисуем
			if (current_x < 1000) PORTC = 0x00; else PORTC = seg_codes[d2];
			PORTA = 0x04; _delay_us(1); PORTA = 0x00; // ќткрыли-закрыли защелку PA2
			// Ёкран 3 (PA3): если меньше 100 Ч гасим, иначе рисуем
			if (current_x < 100) PORTC = 0x00; else PORTC = seg_codes[d3];
			PORTA = 0x08; _delay_us(1); PORTA = 0x00; // ќткрыли-закрыли защелку PA3
			// Ёкран 4 (PA4): если меньше 10 Ч гасим, иначе рисуем
			if (current_x < 10) PORTC = 0x00; else PORTC = seg_codes[d4];
			PORTA = 0x10; _delay_us(1); PORTA = 0x00; // ќткрыли-закрыли защелку PA4
			// Ёкран 5 (PA5): никогда не гасим, даже если там просто ноль
			PORTC = seg_codes[d5];
			PORTA = 0x20; _delay_us(1); PORTA = 0x00; // ќткрыли-закрыли защелку PA5
			_delay_ms(1000);
			current_x += 4;  // Ўаг прогрессии d = 4
		}
	}
}

