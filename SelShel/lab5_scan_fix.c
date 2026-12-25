#define F_CPU 11059200UL

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

#define LCD_RS 7
#define LCD_E  6
#define HOLD_TICKS 200   // 200 * 5 мс = 1 с

// Столбцы PD0, PD1, PD2
const char keyMap[4][3] = {
    {'3', '2', '1'},
    {'6', '5', '4'},
    {'9', '8', '7'},
    {'#', '0', '*'}
};

char previous, pressed;
uint8_t debounce, holdCnt, charCount;

void lcdWrite(uint8_t data, uint8_t rs)
{
    if (rs) PORTD |= (1 << LCD_RS);
    else PORTD &= ~(1 << LCD_RS);

    PORTC = data;
    PORTD |= (1 << LCD_E);
    _delay_us(5);
    PORTD &= ~(1 << LCD_E);
    _delay_us(100);
}

void lcdCmd(uint8_t cmd)
{
    lcdWrite(cmd, 0);
    if (cmd == 0x01) _delay_ms(2);
}

void lcdInit(void)
{
    DDRC = 0xFF;
    DDRD |= (1 << LCD_E) | (1 << LCD_RS);
    _delay_ms(100);

    lcdCmd(0x30);
    _delay_ms(5);
    lcdCmd(0x30);
    _delay_us(150);
    lcdCmd(0x30);
    lcdCmd(0x38);  // Две строки
    lcdCmd(0x06);  // Курсор движется вправо
    lcdCmd(0x01);
    lcdCmd(0x0D);  // Мигающее знакоместо
}

void keyboardInit(void)
{
    DDRA &= ~0x0F;   // Строки на вход
    PORTA &= ~0x0F;
    PORTD &= ~0x07;  // Перед опросом все столбцы выключены
    DDRD |= 0x07;    // Столбцы на выход

    // Timer0: CTC, делитель 256, прерывание каждые 5 мс
    OCR0 = 215;
    TCCR0 = (1 << WGM01) | (1 << CS02) | (1 << CS01);
    TIMSK = (1 << OCIE0);
}

char scanKey(void)
{
    for (int8_t c = 2; c >= 0; c--) {
        PORTD &= ~0x07;
        _delay_us(100);
        PORTD = (PORTD & ~0x07) | (1 << c);
        _delay_us(100);
        uint8_t rows = PINA & 0x0F;
        PORTD &= ~(1 << c);

        for (uint8_t r = 0; r < 4; r++)
            if (rows & (1 << r)) return keyMap[r][c];
    }
    return 0;
}

void displayKey(char key)
{
    lcdWrite(key, 1);
    charCount++;
    if (charCount == 16) lcdCmd(0xC0);
    if (charCount == 32) {
        lcdCmd(0x80);
        charCount = 0;
    }
}

ISR(TIMER0_COMP_vect)
{
    char key = scanKey();

    // Ждём 20 мс без изменения сигнала
    if (key != previous) {
        previous = key;
        debounce = 4;
    }
    if (debounce) {
        debounce--;
        return;
    }

    if (key != pressed) {
        if (pressed == '*' && holdCnt < HOLD_TICKS) displayKey('*');
        pressed = key;
        if (key == '*') holdCnt = 4;  // Уже прошло 4 тика
        else if (key) displayKey(key);
    }
    else if (key == '*' && holdCnt < HOLD_TICKS) {
        if (++holdCnt == HOLD_TICKS) {
            lcdCmd(0x01);
            charCount = 0;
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
