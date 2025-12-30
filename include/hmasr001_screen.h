#ifndef SCREEN_H
#define SCREEN_H

#include <stdlib.h>
#include <avr/io.h>
#include <util/delay.h>
#include "helper.h"
#include "spiAVR.h"

#define RESET PORTB0
#define A0 PORTC5
#define CS PORTB2

#define SWRESET 0x01
#define SLPOUT 0x11
#define COLMOD 0x3A
#define DISPON 0x29

#define CASET 0x2A
#define RASET 0x2B
#define RAMWR 0x2C

#define BLACK 0x0000
#define WHITE 0xFFFF

#define RED     0x001F
#define GREEN   0x07E0
#define BLUE    0xF800
#define YELLOW  0xFFE0
#define ORANGE  0x003F
#define PINK    0xF81F

const uint16_t COLORS[] = {RED, GREEN, BLUE, YELLOW, ORANGE, PINK};

void HardwareReset(){
    //setResetPinToLow;
    PORTB = SetBit(PORTB, RESET, 0);
    _delay_ms(200);
    //setResetPinToHigh;
    PORTB = SetBit(PORTB, RESET, 1);
    _delay_ms(200);
}

void SendCommand(uint8_t command){
    PORTC = SetBit(PORTC, A0, 0);
    PORTB = SetBit(PORTB, CS, 0);
    SPI_SEND(command);
    PORTB = SetBit(PORTB, CS, 1);
}

void SendData(uint8_t data){
    PORTC = SetBit(PORTC, A0, 1);
    PORTB = SetBit(PORTB, CS, 0);
    SPI_SEND(data);
    PORTB = SetBit(PORTB, CS, 1);
}

void ST7735_init(){
    HardwareReset();
    SendCommand(SWRESET);
    _delay_ms(150);
    SendCommand(SLPOUT);
    _delay_ms(200);
    SendCommand(COLMOD);
    SendData(0x05);
    _delay_ms(10);
    SendCommand(DISPON);
    _delay_ms(200);
}

void SetColumn(uint16_t xs, uint16_t xe) {
    SendCommand(CASET);
    SendData(xs >> 8);
    SendData(xs & 0xFF);
    SendData(xe >> 8);
    SendData(xe & 0xFF);
}

void SetRow(uint16_t ys, uint16_t ye) {
    SendCommand(RASET);
    SendData(ys >> 8);
    SendData(ys & 0xFF);
    SendData(ye >> 8);
    SendData(ye & 0xFF);
}

void SetRegion(uint16_t xs, uint16_t xe, uint16_t ys, uint16_t ye) {
    SetColumn(xs, xe);
    SetRow(ys, ye);
    SendCommand(RAMWR);
}

void SetPixel(uint16_t x, uint16_t y, uint16_t color) {
    SetRegion(x,x,y,y);
    SendData(color >> 8);
    SendData(color & 0xFF);
}

void SetScreen(uint16_t color) {
    SetRegion(0, 127, 0, 127);

    for (uint16_t i = 0; i < 128; i++) {
        for (uint16_t j = 0; j < 128; j++) {
            SendData(color >> 8);
            SendData(color & 0xFF);
        }
    }
}

void SetBlock(uint16_t x, uint16_t y, uint16_t color) {
    SetRegion(x,x+16,y,y+16);
    
    for (uint16_t i = x; i < x+16; i++) {
        for (uint16_t j = y; j < y+16; j++) {
            SendData(color >> 8);
            SendData(color & 0xFF);
        }
    }
}

uint16_t RandomColor() {
    int count = sizeof(COLORS) / sizeof(COLORS[0]);
    return COLORS[rand() % count];
}

const unsigned char ROWS = 8;
const unsigned char COLUMNS = 8;

typedef struct cell {
    uint16_t x;
    uint16_t y;
    uint16_t color;
    bool isFalling;
};

cell playfield[ROWS][COLUMNS];

void SetCell(cell block) {
    SetRegion(block.x,block.x+16,block.y,block.y+16);
    
    for (uint16_t i = block.x; i < block.x+16; i++) {
        for (uint16_t j = block.y; j < block.y+16; j++) {
            SendData(block.color >> 8);
            SendData(block.color & 0xFF);
        }
    }
}

void UpdateScreen() {
    for(int i = 0; i < ROWS; i++) {
        for(int j = 0; j < COLUMNS; j++) {
            SetCell(playfield[i][j]);
        }
    }
}




#endif /* SCREEN_H */