/* PIC16F877A Keypad + LCD + EEPROM Password System (XC8)
   Fixed: PIC16F877A has no LAT registers ? replaced LATB with PORTB.
*/

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#pragma config FOSC = HS
#pragma config WDTE = OFF
#pragma config PWRTE = OFF
#pragma config BOREN = OFF
#pragma config LVP = ON
#pragma config CPD = OFF
#pragma config WRT = OFF
#pragma config CP = OFF

#define _XTAL_FREQ 20000000UL

/* LCD control pins */
#define RS RD0
#define RW RD1
#define EN RD2

/* LEDs */
#define RED RD6
#define GREEN RD7

/* EEPROM settings */
#define PASSWORD_ADDRESS_BASE 0x00
#define PASSWORD_LENGTH 4

/* Keypad layout */
const char KEYS[4][3] = {
    {'1','2','3'},
    {'4','5','6'},
    {'7','8','9'},
    {'*','0','#'}
};

/* ---------------- LCD Functions ---------------- */
void lcd_command(unsigned char cmd) {
    PORTC = cmd;
    RS = 0;
    RW = 0;
    EN = 1;
    __delay_ms(2);
    EN = 0;
    __delay_ms(2);
}

void lcd_data(unsigned char data) {
    PORTC = data;
    RS = 1;
    RW = 0;
    EN = 1;
    __delay_ms(2);
    EN = 0;
    __delay_ms(2);
}

void lcd_string(const char *s) {
    while(*s) lcd_data(*s++);
}

void lcd_initialize() {
    __delay_ms(20);
    lcd_command(0x38); // 8-bit, 2 lines
    lcd_command(0x0C); // Display ON, cursor OFF
    lcd_command(0x06); // Increment cursor
    lcd_command(0x01); // Clear display
}

/* ---------------- EEPROM ---------------- */
uint8_t eeprom_read_byte(uint8_t addr) {
    EEADR = addr;
    EECON1bits.EEPGD = 0;
    EECON1bits.RD = 1;
    return EEDATA;
}

void eeprom_write_byte(uint8_t addr, uint8_t val) {
    EEADR = addr;
    EEDATA = val;
    EECON1bits.EEPGD = 0;
    EECON1bits.WREN = 1;
    INTCONbits.GIE = 0;
    EECON2 = 0x55;
    EECON2 = 0xAA;
    EECON1bits.WR = 1;
    INTCONbits.GIE = 1;
    while(EECON1bits.WR);
    EECON1bits.WREN = 0;
}

void init_default_password() {
    bool empty = true;
    for(uint8_t i=0;i<PASSWORD_LENGTH;i++){
        if(eeprom_read_byte(PASSWORD_ADDRESS_BASE+i) != 0x00){
            empty = false;
            break;
        }
    }
    if(empty){
        const char def[] = "0000";
        for(uint8_t i=0;i<PASSWORD_LENGTH;i++)
            eeprom_write_byte(PASSWORD_ADDRESS_BASE+i, def[i]);
    }
}

/* ---------------- Keypad Read ---------------- */
char keypad_getkey(void) {
    for (uint8_t col = 0; col < 3; col++) {
        PORTB = (PORTB & 0b11111000) | (1 << col); // Set column high
        __delay_ms(5);

        if (RB4) return KEYS[0][col];
        if (RB5) return KEYS[1][col];
        if (RB6) return KEYS[2][col];
        if (RB7) return KEYS[3][col];
    }
    return '\0';
}

/* ---------------- Change Password ---------------- */
void change_password(void) {
    char new_pass[PASSWORD_LENGTH] = {0};
    lcd_command(0x01);
    lcd_string("New password:");
    lcd_command(0xC0);

    uint8_t idx = 0;
    while (idx < PASSWORD_LENGTH) {
        char k = keypad_getkey();
        
        if (k != '\0') {
            if(idx == 0 && k == '*') continue;
            new_pass[idx] = k;
            lcd_data('*');
            idx++;
            while (keypad_getkey() != '\0') __delay_ms(20);
        }
        __delay_ms(20);
    }

    // Save new password to EEPROM
    for (uint8_t i = 0; i < PASSWORD_LENGTH; i++)
        eeprom_write_byte(PASSWORD_ADDRESS_BASE + i, new_pass[i]);

    lcd_command(0x01);
    lcd_string("Password changed");
    __delay_ms(2000);
}

/* ---------------- MAIN ---------------- */
int main(void) {
    ADCON1 = 0x06;  // all ports digital

    TRISC = 0x00;  // LCD data
    TRISD = 0x00;  // LCD ctrl + LEDs
    TRISB = 0b11110000; // Columns output, rows input

    PORTB = 0x00;
    PORTC = 0x00;
    PORTD = 0x00;

    lcd_initialize();
    init_default_password();

    char entered[PASSWORD_LENGTH] = {0};

    while(1){
        lcd_command(0x01);
        lcd_string("Enter password:");
        lcd_command(0xC0);

        uint8_t idx = 0;
        while(idx < PASSWORD_LENGTH){
            char k = keypad_getkey();
            if(k != '\0'){
                if(idx == 0 && k == '#') continue;
                entered[idx] = k;
                lcd_data('*');
                idx++;
                while(keypad_getkey() != '\0') __delay_ms(20);
            }
            __delay_ms(20);
        }

        // Check password
        bool ok = true;
        for(uint8_t i=0;i<PASSWORD_LENGTH;i++){
            if(entered[i] != eeprom_read_byte(PASSWORD_ADDRESS_BASE+i)){
                ok = false;
                break;
            }
        }

        if(ok){
            lcd_command(0x01);
            lcd_string("ACCESS GRANTED");
            GREEN = 1;
            RED = 0;
            __delay_ms(2000);
            GREEN = 0;

            // Ask user if they want to change password
            lcd_command(0x01);
            lcd_string("Press * to change");
            lcd_command(0xC0);
            lcd_string("or # to continue");

            char k = '\0';
            while(k != '*' && k != '#') {
                k = keypad_getkey();
                __delay_ms(20);
            }

            if(k == '*') {
                __delay_ms(20);
                change_password();
            }
        }
        else{
            lcd_command(0x01);
            lcd_string("WRONG PASSWORD");
            RED = 1;
            GREEN = 0;
            __delay_ms(2000);
            RED = 0;
        }
    }
}
