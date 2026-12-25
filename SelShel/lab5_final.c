#define F_CPU 11059200UL

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <stdint.h>

#define RS        (1u << PD7)
#define EN        (1u << PD6)
#define COLS      0x07u
#define ROWS      0x0Fu
#define DEBOUNCE  4    // 20 мс
#define HOLD      200  // 1 с

const char keys[4][3] = {
    {'1','2','3'}, {'4','5','6'},
    {'7','8','9'}, {'*','0','#'}
};

volatile uint8_t tick;
uint8_t position;

// 11 059 200 / (8 * (6911 + 1)) = 200 Гц. Один тик равен 5 мс.
void timer1Init(void) {
    TCCR1B = 0;
    TCCR1A = 0;
    TCNT1 = 0;
    OCR1A = 6911;
    TIFR = (1 << OCF1A);
    TIMSK |= (1 << OCIE1A);
    TCCR1B = (1 << WGM12) | (1 << CS11);  // CTC, делитель 8
}

ISR(TIMER1_COMPA_vect) {
    ++tick;
}

// RS=0: команда, RS=1: символ. Запись по спаду E.
void lcdWrite(uint8_t data, uint8_t rs) {
    if (rs) PORTD |= RS;
    else PORTD &= ~RS;
    PORTC = data;
    _delay_us(1);
    PORTD |= EN;
    _delay_us(5);
    PORTD &= ~EN;
    if (!rs && data == 0x01) _delay_ms(3);
    else _delay_us(60);
}

void lcdCmd(uint8_t cmd) {
    lcdWrite(cmd, 0);
}

void lcdClear(void) {
    lcdCmd(0x01);  // Очистить обе строки, установить адрес 0
    position = 0;
}

void lcdInit(void) {
    PORTD &= ~(EN | RS | COLS);
    DDRD |= EN | RS | COLS;
    DDRC = 0xFF;
    DDRA &= ~ROWS;
    PORTA &= ~ROWS;  // PA0..PA3 без внутренних подтяжек
    _delay_ms(100);
    lcdCmd(0x30);
    _delay_ms(5);
    lcdCmd(0x30);
    _delay_us(150);
    lcdCmd(0x30);
    lcdCmd(0x38);  // 8 линий данных, 2 строки
    lcdCmd(0x06);  // После записи сдвинуть курсор вправо
    lcdClear();
    lcdCmd(0x0D);  // D=1, C=0, B=1: мигающее знакоместо без подчёркивания
}

void lcdPut(char key) {
    lcdWrite((uint8_t)key, 1);
    ++position;
    if (position == 16) {
        lcdCmd(0xC0);  // Начало второй строки
    } else if (position == 32) {
        position = 0;
        lcdCmd(0x80);  // Начало первой строки
    }
}

// Сканируем PD2, PD1, PD0.
char scanKey(void) {
    for (uint8_t col = 0; col < 3; ++col) {
        PORTD = (PORTD & ~COLS) | (4u >> col);
        _delay_us(10);
        uint8_t rows = PINA & ROWS;
        if (rows) {
            PORTD &= ~COLS;
            for (uint8_t r = 0; r < 4; ++r)
                if (rows == (1u << r)) return keys[r][col];
            return 0;
        }
    }
    PORTD &= ~COLS;
    return 0;
}

// Подавление дребезга и обработка нажатий
void processKey(char raw, uint8_t now) {
    static char candidate, pressed;
    static uint8_t changedAt, starStart, cleared;

    if (raw != candidate) {
        candidate = raw;
        changedAt = now;
    }
    if ((uint8_t)(now - changedAt) < DEBOUNCE) return;

    if (candidate != pressed) {
        // Только короткое нажатие даёт символ '*'.
        if (pressed == '*' && !cleared) lcdPut('*');
        pressed = candidate;
        if (pressed == '*') {
            starStart = changedAt;
            cleared = 0;
        } else if (pressed) lcdPut(pressed);
    }

    if (pressed == '*' && !cleared && (uint8_t)(now - starStart) >= HOLD) {
        lcdClear();
        cleared = 1;  // Очистили один раз
    }
}

int main(void) {
    lcdInit();
    timer1Init();
    uint8_t last = tick;
    sei();
    while (1) {
        uint8_t now = tick;
        if (now == last) continue;
        last = now;
        processKey(scanKey(), now);
    }
}
