#define F_CPU 11059200UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

#define LCD_RS 7
#define LCD_E 6
#define HOLD_TICKS 43  // Около 1 секунды

const char keyMap[4][3] = {
    {'1', '2', '3'},
    {'4', '5', '6'},
    {'7', '8', '9'},
    {'*', '0', '#'}
};

volatile uint8_t charCount = 0;
char prevKey = 0;
uint8_t holdCount = 0;

// Запись команды или данных в ЖКИ
void lcdWrite(uint8_t value, uint8_t rs)
{
    if (rs) PORTD |= (1 << LCD_RS);
    else    PORTD &= ~(1 << LCD_RS);

    PORTC = value;
    PORTD |= (1 << LCD_E);
    _delay_us(5);
    PORTD &= ~(1 << LCD_E);

    if (rs) _delay_us(100);
    else    _delay_ms(2);
}

void lcdCmd(uint8_t cmd)  { lcdWrite(cmd, 0); }
void lcdData(uint8_t ch)  { lcdWrite(ch, 1); }

void lcdInit(void)
{
    DDRC = 0xFF;
    DDRD |= (1 << LCD_E) | (1 << LCD_RS);
    _delay_ms(100);
    lcdCmd(0x30);
    _delay_ms(5);
    lcdCmd(0x30);
    lcdCmd(0x30);
    lcdCmd(0x38);
    lcdCmd(0x0E);
    lcdCmd(0x06);
    lcdCmd(0x01);
}

void keypadInit(void)
{
    DDRA &= ~0x0F;
    PORTA &= ~0x0F;

    DDRD |= 0x03;      // PD0, PD1 — выходы
    DDRD &= ~(1 << PD2); // PD2 — вход INT2
    PORTD &= ~0x07;
}

void printKey(char key)
{
    if (charCount == 32) {
        lcdCmd(0x01);
        charCount = 0;
    }

    if (charCount == 16)
        lcdCmd(0xC0);

    lcdData(key);
    charCount++;
}

// INT2 не выполняет очистку по отдельной кнопке.
ISR(INT2_vect)
{
}

// INT1 — очистка при длительном удержании '#'.
ISR(INT1_vect)
{
    PORTD &= ~(1 << PD1);
    lcdCmd(0x01);
    charCount = 0;
}

// Прерывание таймера — опрос клавиатуры каждые 23,7 мс
ISR(TIMER0_OVF_vect)
{
    char key = 0;

    // PD1 и PD2 участвуют в сканировании.
    EIMSK &= ~((1 << INT1) | (1 << INT2));
    DDRD |= (1 << PD2);

    for (uint8_t col = 0; col < 3 && !key; col++) {
        PORTD = (PORTD & 0xF8) | (1 << (2 - col));
        _delay_us(5);
        uint8_t rows = PINA & 0x0F;

        for (uint8_t row = 0; row < 4; row++) {
            if (rows & (1 << row)) {
                key = keyMap[row][col];
                break;
            }
        }
    }

    PORTD &= ~0x07;
    DDRD &= ~(1 << PD2);
    _delay_us(5);
    EIFR = (1 << INTF1) | (1 << INTF2);
    EIMSK |= (1 << INT1) | (1 << INT2);

    // Короткое нажатие # — символ, долгое — очистка.
    if (key == '#') {
        if (holdCount < HOLD_TICKS) {
            holdCount++;

            if (holdCount == HOLD_TICKS) {
                PORTD |= (1 << PD1); // Фронт вызывает INT1
            }
        }
    } else {
        if (holdCount > 0 && holdCount < HOLD_TICKS)
            printKey('#');

        holdCount = 0;

        if (key && key != prevKey)
            printKey(key);
    }

    prevKey = key;
}

int main(void)
{
    lcdInit();
    keypadInit();

    // INT1 и INT2 по нарастающему фронту
    EICRA |= (1 << ISC11) | (1 << ISC10)
           | (1 << ISC21) | (1 << ISC20);
    EIFR = (1 << INTF1) | (1 << INTF2);
    EIMSK |= (1 << INT1) | (1 << INT2);

    // Timer0, делитель 1024
    TCNT0 = 0;
    TIFR = (1 << TOV0);
    TIMSK |= (1 << TOIE0);
    TCCR0 = (1 << CS02) | (1 << CS01) | (1 << CS00);

    sei();

    while (1) {}
}
