#define F_CPU 11059200UL

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

#define LCD_RS 7
#define LCD_E  6
#define HOLD_TICKS 200   // 200 * 5 мс = 1 с

// Столбцы идут в порядке PD0, PD1, PD2.
const char keyMap[4][3] = {
    {'3', '2', '1'},
    {'6', '5', '4'},
    {'9', '8', '7'},
    {'#', '0', '*'}
};

volatile uint8_t row, col, charCount;
char previous, pressed;
uint8_t debounce, holdCnt;

void lcdCmd(uint8_t cmd)
{
    PORTD &= ~(1 << LCD_RS);
    PORTC = cmd;
    PORTD |= (1 << LCD_E);
    _delay_us(5);
    PORTD &= ~(1 << LCD_E);
    _delay_ms(2);
}

void lcdData(uint8_t data)
{
    PORTD |= (1 << LCD_RS);
    PORTC = data;
    PORTD |= (1 << LCD_E);
    _delay_us(5);
    PORTD &= ~(1 << LCD_E);
    _delay_us(100);
}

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

void keyboardInit(void)
{
    // Подключение клавиатуры по методичке.
    DDRA &= ~0x0F;
    PORTA &= ~0x0F;
    PORTD &= ~0x07;
    DDRD |= 0x07;

    // INT0..INT2 по нарастающему фронту.
    EICRA = (1 << ISC01) | (1 << ISC00)
          | (1 << ISC11) | (1 << ISC10)
          | (1 << ISC21) | (1 << ISC20);
    EIFR = 0x07;
    EIMSK = 0x07;

    // Прерывание таймера каждые 5 мс.
    OCR0 = 215;
    TCCR0 = (1 << WGM01) | (1 << CS02) | (1 << CS01);
    TIMSK = (1 << OCIE0);
}

void displayKey(char key)
{
    if (charCount == 32) {
        lcdCmd(0x01);
        charCount = 0;
    }
    if (charCount == 16) lcdCmd(0xC0);
    lcdData(key);
    charCount++;
}

void printKey(void)
{
    PORTD &= ~0x07;
    displayKey(keyMap[row][col]);
}

ISR(INT0_vect) { col = 0; printKey(); }
ISR(INT1_vect) { col = 1; printKey(); }
ISR(INT2_vect) { col = 2; printKey(); }

ISR(TIMER0_COMP_vect)
{
    char key = 0;
    uint8_t r, c, foundRow = 0, foundCol = 0;

    // Сканируем столбцы, временно запрещая внешние прерывания.
    EIMSK = 0;

    for (c = 0; c < 3 && !key; c++) {
        PORTD = (PORTD & ~0x07) | (1 << c);
        _delay_us(5);
        for (r = 0; r < 4; r++) {
            if (PINA & (1 << r)) {
                key = keyMap[r][c];
                foundRow = r;
                foundCol = c;
                break;
            }
        }
    }

    PORTD &= ~0x07;
    _delay_us(5);
    EIFR = 0x07;
    EIMSK = 0x07;

    // Подтверждение состояния в трёх опросах (10 мс).
    if (key != previous) {
        previous = key;
        debounce = 0;
        return;
    }
    if (debounce < 2) {
        debounce++;
        if (debounce < 2) return;
    }

    if (pressed == '#') {
        if (key == '#') {
            if (holdCnt < HOLD_TICKS && ++holdCnt == HOLD_TICKS) {
                lcdCmd(0x01);
                charCount = 0;
            }
            return;
        }
        // Короткое нажатие '#' выводим при отпускании.
        pressed = 0;
        if (holdCnt < HOLD_TICKS) {
            row = 3;
            col = 0;
            PORTD |= (1 << col);
        }
        return;
    }

    if (key != pressed) {
        pressed = key;
        if (key == '#') {
            holdCnt = 2;  // 10 мс уже прошло при подтверждении
        } else if (key) {
            row = foundRow;
            col = foundCol;
            PORTD |= (1 << col);  // Импульс вызывает INT0, INT1 или INT2
        }
    }
}

int main(void)
{
    lcdInit();
    keyboardInit();
    sei();
    while (1) {}
}
