#ifndef F_CPU
#define F_CPU 11059200UL
#endif

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

const char keys[4][3] = {
    {'1', '2', '3'},
    {'4', '5', '6'},
    {'7', '8', '9'},
    {'*', '0', '#'}
};

// rs = 0: команда, rs = 1: символ
void lcd(uint8_t data, uint8_t rs)
{
    if (rs) PORTD |= (1 << PD7);
    else    PORTD &= ~(1 << PD7);

    PORTC = data;
    _delay_us(5);
    PORTD |= (1 << PD6);
    _delay_us(5);
    PORTD &= ~(1 << PD6);
    _delay_ms(5);
}

void lcdInit(void)
{
    const uint8_t heart[8] = {
        0b00000,
        0b01010,
        0b11111,
        0b11111,
        0b11111,
        0b01110,
        0b00100,
        0b00000
    };

    DDRC = 0xFF;
    DDRD |= (1 << PD6) | (1 << PD7);
    PORTD &= ~((1 << PD6) | (1 << PD7));

    _delay_ms(100);
    lcd(0x30, 0);
    lcd(0x30, 0);
    lcd(0x30, 0);
    lcd(0x38, 0);
    lcd(0x0E, 0);
    lcd(0x06, 0);
    lcd(0x01, 0);

    lcd(0x40, 0); // Запись сердечка в CGRAM
    for (uint8_t i = 0; i < 8; i++)
        lcd(heart[i], 1);

    lcd(0x80, 0);
    lcd('O', 1);
    lcd('K', 1);
}

// Сканирование как в методичке: PD2, PD1, PD0 -> PA0-PA3
char readKey(void)
{
    for (uint8_t col = 0; col < 3; col++) {
        PORTD = (PORTD & 0xF8) | (1 << (2 - col));
        _delay_us(20);

        for (uint8_t row = 0; row < 4; row++) {
            if (PINA & (1 << row)) {
                PORTD &= ~0x07;
                return keys[row][col];
            }
        }
    }

    PORTD &= ~0x07;
    return 0;
}

// Каждые 20 мс формируем фронт на PD2 (INT2)
ISR(TIMER1_COMPA_vect)
{
    PORTD |= (1 << PD2);
}

// Внешнее прерывание: опрос клавиатуры и вывод
ISR(INT2_vect)
{
    static char last = 0;
    static char stable = 0;
    static uint8_t pos = 0;
    static uint8_t first = 1;

    char key = readKey();

    // Два одинаковых результата опроса подряд
    if (key == last && key != stable) {
        stable = key;

        if (key) {
            if (first || pos == 32) {
                lcd(0x01, 0);
                first = 0;
                pos = 0;
            }

            if (pos == 16) lcd(0xC0, 0);

            lcd(key == '5' ? 0 : key, 1);
            pos++;
        }
    }

    last = key;
}

int main(void)
{
    lcdInit();

    // PD0-PD2 — выходы, PA0-PA3 — входы без подтяжки
    DDRD |= 0x07;
    PORTD &= ~0x07;
    DDRA &= ~0x0F;
    PORTA &= ~0x0F;

    // INT2 по нарастающему фронту
    EICRA = (1 << ISC21) | (1 << ISC20);
    EIFR = (1 << INTF2);
    EIMSK = (1 << INT2);

    // Таймер 1: CTC, делитель 64, период 20 мс
    TCCR1A = 0;
    TCNT1 = 0;
    OCR1A = 3455;
    TIFR = (1 << OCF1A);
    TIMSK |= (1 << OCIE1A);
    TCCR1B = (1 << WGM12) | (1 << CS11) | (1 << CS10);

    sei();

    while (1) {
    }
}
