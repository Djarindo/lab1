#define F_CPU 11059200UL

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

#define LCD_RS 7
#define LCD_E  6
#define HOLD_TICKS 400   // 400 * 2.5 мс = 1 с

// Столбцы идут в порядке PD0, PD1, PD2.
const char keyMap[4][3] = {
    {'3', '2', '1'},
    {'6', '5', '4'},
    {'9', '8', '7'},
    {'#', '0', '*'}
};

volatile uint8_t charCount;
char previous, pressed;
uint16_t holdCnt;
uint8_t debounce;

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
    lcdCmd(0x38); // 8 бит, 2 строки, шрифт 5x7
    lcdCmd(0x0D); // Включить дисплей и мигающее знакоместо (D=1, C=0, B=1)
    lcdCmd(0x06); // Автосдвиг курсора вправо
    lcdCmd(0x01); // Очистка экрана и возврат в начало
}

void keyboardInit(void)
{
    // Строки PA0..PA3 на выход (в покое '1'), столбцы PD0..PD2 на вход с подтяжкой к '+5В'
    PORTA |= 0x0F;
    DDRA  |= 0x0F;
    DDRD  &= ~0x07;
    PORTD |= 0x07;

    // Прерывание Таймера 0 каждые 2.5 мс (режим CTC, предделитель 256)
    OCR0 = 107;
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

ISR(TIMER0_COMP_vect)
{
    char key = 0;

    // 1. Сканирование матрицы "бегущим нулём"
    for (uint8_t r = 0; r < 4 && !key; r++) {
        PORTA = (PORTA | 0x0F) & ~(1 << r);
        _delay_us(5);

        uint8_t cols = (~PIND) & 0x07;
        if (cols) {
            for (uint8_t c = 0; c < 3; c++) {
                if (cols & (1 << c)) {
                    key = keyMap[r][c];
                    break;
                }
            }
        }
    }
    PORTA |= 0x0F;

    // 2. Подавление дребезга (10 мс = 4 интервала по 2.5 мс)
    if (key != previous) {
        previous = key;
        debounce = 0;
        return;
    }
    if (debounce < 4) {
        debounce++;
        return;
    }

    // 3. Обработка длительного удержания и отпускания '*'
    if (pressed == '*') {
        if (key == '*') {
            if (holdCnt < HOLD_TICKS && ++holdCnt == HOLD_TICKS) {
                lcdCmd(0x01);
                charCount = 0;
            }
            return;
        }
        pressed = 0;
        if (holdCnt < HOLD_TICKS) {
            displayKey('*');
        }
        return;
    }

    // 4. Фиксация нового нажатия
    if (key != pressed) {
        pressed = key;
        if (key == '*') {
            holdCnt = 4; // 10 мс уже прошло при антидребезге
        } else if (key) {
            displayKey(key);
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
