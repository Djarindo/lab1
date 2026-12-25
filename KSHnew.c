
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

uint8_t row = 3, col;
uint8_t charCount, pressed, holdCnt, released, seen;
char previous;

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
    lcdCmd(0x30); //метода
    _delay_ms(5);
    lcdCmd(0x30);
    lcdCmd(0x30); //
    
    lcdCmd(0x38); // восьмибитная шина 2 строки
    lcdCmd(0x0E); // включить дисплей без мигания символа
    lcdCmd(0x06); // перемещение курсора
    lcdCmd(0x01); // очистка и в начало
}

void keyboardInit(void)
{
    PORTA |= 0x0F;  // В покое все строки имеют уровень 1
    DDRA  |= 0x0F;
    DDRD  &= ~0x07;
    PORTD |= 0x07;  // Подтяжка входов PD0..PD2 к единице
    _delay_us(10);

    // INT0, INT1 и INT2 по спадающему фронту
    EICRA = (1 << ISC01) | (1 << ISC11) | (1 << ISC21);
    EIFR  = (1 << INTF0) | (1 << INTF1) | (1 << INTF2);
    EIMSK = (1 << INT0) | (1 << INT1) | (1 << INT2);

    // Таймер 0: 5 мс на строку, полный проход за 20 мс.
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
    if (seen || (PIND & (1 << col))) return;
    seen = 1;
    char key = keyMap[row][col];

    // Принимаем клавишу после двух проходов подряд.
    if (previous != key) {
        previous = key;
        return;
    }

    pressed = 1;
    EIMSK = 0;  // До отпускания остаёмся на этой строке
    if (key == '#') holdCnt = 4;  // Уже прошло 20 мс
    else displayKey(key);
}

ISR(INT0_vect) { 
    col = 0; 
    printKey(); 
}

ISR(INT1_vect) { 
    col = 1; 
    printKey(); 
}

ISR(INT2_vect) { 
    col = 2; 
    printKey(); 
}

ISR(TIMER0_COMP_vect)
{
    if (!pressed) {
        if (!seen && previous == keyMap[row][col]) previous = 0;
    } else if (PIND & (1 << col)) {
        // Три проверки отпускания подряд.
        if (++released < 3) 
            return;
        
        if (holdCnt && holdCnt < HOLD_TICKS) 
            displayKey('#');
        
        pressed = released = holdCnt = previous = 0;
        EIFR = 0x07;
        EIMSK = 0x07;
        } 
        
        else {
            released = 0;
            if (holdCnt && holdCnt < HOLD_TICKS) {
                holdCnt++;
                if (holdCnt == HOLD_TICKS) {
                    lcdCmd(0x01);
                    charCount = 0;
                }
            }
            return;
    }

    seen = 0;
    row = (row + 1) % 4;
    PORTA = (PORTA | 0x0F) & ~(1 << row);
}

int main(void)
{
    lcdInit();
    keyboardInit();
    sei();
    while (1) {}
}
