#include "timerISR.h"
#include "helper.h"
#include "LCD.h"
#include "stdio.h"
#include "periph.h"
#include "hmasr001_screen.h"
#include "spiAVR.h"
#include "avr/eeprom.h"

#define NUM_TASKS 6 //TODO: Change to the number of tasks being used

//GLOBAL VARIBIABLE
unsigned int VRx;
unsigned int VRy;

enum directions {REST, UP, DOWN, LEFT, RIGHT} direction;

unsigned char StartButton;
unsigned char ResetButton;

unsigned char noteIndex = 0;

uint16_t currentScore = 0;
uint16_t highScore = 0;
uint16_t EEMEM savedHighestScore = 0;

void SaveHighScore(uint16_t score) {
    eeprom_update_word(&savedHighestScore, score);
}

uint16_t LoadHighScore() {
    return eeprom_read_word(&savedHighestScore);
}

//char scoreBuffer[4];

//Task struct for concurrent synchSMs implmentations
typedef struct _task{
	signed 	 char state; 		//Task's current state
	unsigned long period; 		//Task period
	unsigned long elapsedTime; 	//Time elapsed since last task tick
	int (*TickFct)(int); 		//Task tick function
} task;


//TODO: Define Periods for each task
// e.g. const unsined long TASK3_PERIOD = <PERIOD>

const unsigned long TASK1_PERIOD = 20;
const unsigned long TASK2_PERIOD = 20;
const unsigned long TASK3_PERIOD = 100;
const unsigned long TASK4_PERIOD = 100;
const unsigned long TASK5_PERIOD = 100;
const unsigned long TASK6_PERIOD = 500;
// const unsigned long TASK7_PERIOD = 100;

const unsigned long GCD_PERIOD = 20;//TODO:Set the GCD Period

task tasks[NUM_TASKS]; // declared task array with 5 tasks

void TimerISR() {
	for ( unsigned int i = 0; i < NUM_TASKS; i++ ) {                   // Iterate through each task in the task array
		if ( tasks[i].elapsedTime == tasks[i].period ) {           // Check if the task is ready to tick
			tasks[i].state = tasks[i].TickFct(tasks[i].state); // Tick and set the next state for this task
			tasks[i].elapsedTime = 0;                          // Reset the elapsed time for the next tick
		}
		tasks[i].elapsedTime += GCD_PERIOD;                        // Increment the elapsed time by GCD_PERIOD
	}
}

const long runaway[16] = {1517, 1517, 1517, 3034, 1607, 1607, 1607, 3214, 1804, 1804, 1804, 3608, 2273, 2273, 2408, 1517};

unsigned char musicSpeed = 8;
void PlayMusic() {
    static unsigned char noteCount = 0;
    
    if (noteCount == 0) {
        ICR1 = runaway[noteIndex];
        OCR1A = ICR1/2;
        noteIndex = (noteIndex + 1);// % 16;
        if (noteIndex == 16) {
            if (musicSpeed == 2) musicSpeed = 16;
            musicSpeed = musicSpeed / 2;
            noteIndex %= 16;
        }
                                                    
    } if (noteCount > (musicSpeed/2)) {
        OCR1A = 0;
    }
    noteCount = (noteCount + 1) % musicSpeed;
}

void StopMusic() {
    noteIndex = 0;
    OCR1A = 0;
}

void Playfield_Init(cell field[ROWS][COLUMNS]) {
    for(int i = 0; i < ROWS; i++) {
        for(int j = 0; j < COLUMNS; j++) {
            field[i][j].x = j * 16;
            field[i][j].y = i * 16;
            field[i][j].color = BLACK;
            field[i][j].isFalling = false;
        }
    }
}

void ClearPlayfield(cell field[ROWS][COLUMNS]) {
    for(int i = 0; i < ROWS; i++) {
        for(int j = 0; j < COLUMNS; j++) {
            field[i][j].color = BLACK;
            field[i][j].isFalling = false;
        }
    }
}

void CopyPlayfield(cell destination[ROWS][COLUMNS], cell source[ROWS][COLUMNS]) {
    for (int i = 0; i < ROWS; i++) {
        for (int j = 0; j < COLUMNS; j++) {
            destination[i][j] = source[i][j];
        }
    }
}

void NewBlock() {
    int count;
    uint16_t color = RandomColor();
    if (playfield[0][COLUMNS/2].color == BLACK) {
        count = rand() % 4;

        if(count == 0) {
            playfield[0][COLUMNS/2].color = color;
            playfield[0][COLUMNS/2].isFalling = true;
            playfield[0][(COLUMNS/2)+1].color = color;
            playfield[0][(COLUMNS/2)+1].isFalling = true;
            playfield[0][(COLUMNS/2)-1].color = color;
            playfield[0][(COLUMNS/2)-1].isFalling = true;
        } else if (count == 1) {
            playfield[0][(COLUMNS/2)-1].color = color;
            playfield[0][(COLUMNS/2)-1].isFalling = true;
            playfield[0][COLUMNS/2].color = color;
            playfield[0][COLUMNS/2].isFalling = true;
            playfield[1][COLUMNS/2].color = color;
            playfield[1][COLUMNS/2].isFalling = true;
        } else if (count == 2) {
            playfield[1][(COLUMNS/2)+1].color = color;
            playfield[1][(COLUMNS/2)+1].isFalling = true;
            playfield[0][COLUMNS/2].color = color;
            playfield[0][COLUMNS/2].isFalling = true;
            playfield[1][COLUMNS/2].color = color;
            playfield[1][COLUMNS/2].isFalling = true;
        } else {
            playfield[0][COLUMNS/2].color = color;
            playfield[0][COLUMNS/2].isFalling = true;
            playfield[1][COLUMNS/2].color = color;
            playfield[1][COLUMNS/2].isFalling = true;
        }
    }
}

bool ReachedTheTop() {
    return (playfield[0][COLUMNS/2].color != BLACK && !playfield[0][COLUMNS/2].isFalling);
}

void DropRow(int shift) {
    
    if(shift == 1) {
        for (int i = ROWS-1; i >= 0; i--) {
        for (int j = COLUMNS; j >= 0; j--) {
            if ((playfield[i][j].isFalling) && (i+1 < ROWS) && (playfield[i+1][j].color == BLACK)) {
                
                playfield[i+1][j].color = playfield[i][j].color;
                playfield[i+1][j].isFalling = true;
                
                playfield[i][j].color = BLACK;
                playfield[i][j].isFalling = false;
                
                if ((playfield[i+1][j+shift].color == BLACK) && (j+shift >= 0) && (j+shift < COLUMNS)) {
                    playfield[i+1][j+shift].color = playfield[i+1][j].color;
                    playfield[i+1][j+shift].isFalling = true;

                    playfield[i+1][j].color = BLACK;
                    playfield[i+1][j].isFalling = false;
                }
            }
        }
    } 
    } else {
    for (int i = ROWS-1; i >= 0; i--) {
        for (int j = 0; j < COLUMNS; j++) {
            if ((playfield[i][j].isFalling) && (i+1 < ROWS) && (playfield[i+1][j].color == BLACK)) {
                
                playfield[i+1][j].color = playfield[i][j].color;
                playfield[i+1][j].isFalling = true;
                
                playfield[i][j].color = BLACK;
                playfield[i][j].isFalling = false;
                
                if ((playfield[i+1][j+shift].color == BLACK) && (j+shift >= 0) && (j+shift < COLUMNS)) {
                    playfield[i+1][j+shift].color = playfield[i+1][j].color;
                    playfield[i+1][j+shift].isFalling = true;

                    playfield[i+1][j].color = BLACK;
                    playfield[i+1][j].isFalling = false;
                }
            }
        }
    } 
    }
}

bool BlockLanded() {
    bool landed = false;

    for (int i = ROWS - 1; i >= 0; i--) {
        for (int j = 0; j < COLUMNS; j++) {
            if (playfield[i][j].color != BLACK && playfield[i][j].isFalling) {
                if (i == ROWS - 1) {
                    landed = true;
                }
                if (playfield[i + 1][j].color != BLACK && !playfield[i + 1][j].isFalling) {
                    landed = true;
                }
            }
        }
    }

    if (landed) {
        for (int i = ROWS - 1; i >= 0; i--) {
            for (int j = 0; j < COLUMNS; j++) {
                if (playfield[i][j].isFalling) {
                    playfield[i][j].isFalling = false;
                }
            }
        }
    }

    return landed;
}

void ClearRow() {
    bool fullRow;
    for (int i = ROWS-1; i >= 0; i--) {
        fullRow = true;
        for (int j = 0; j < COLUMNS; j++) {
            if (playfield[i][j].color == BLACK) {
                fullRow = false;
                break;
            }
        }

        if (fullRow) {
            for (int m = i; m > 0; m--) {
                for (int n = 0; n < COLUMNS; n++) {
                    playfield[m][n].color = playfield[m-1][n].color;
                }
            }
            i++;
            currentScore += 10;

            if (currentScore > highScore) {
                highScore = currentScore;
                SaveHighScore(highScore);
            }
        }
    }
}

void UpdatePlayfield(int shift) {
    if (BlockLanded()) {
        ClearRow();
        NewBlock();
    } else {
        DropRow(shift);
    }
}


//TODO: Create your tick functions for each task
enum TaskJoyStick_States {TJS_Start, TJS_Active} TJS_State;
int TaskJoyStick_Tick(int state);

enum TaskDirection_States {TD_Start, TD_Active} TD_State;
int TaskDirection_Tick(int state);

enum TaskButton_States {TB_Start, TB_Active} TB_State;
int TaskButton_Tick(int state);

enum TaskMusic_States {TM_Start, TM_Wait, TM_Play} TM_State;
int TaskMusic_Tick(int state);

enum TaskLCD_States {TLCD_Start, TLCD_Play, TLCD_Pause} TLCD_State;
int TaskLCD_Tick(int state);

enum TaskGame_States {TG_Start, TG_Wait, TG_Action} TG_State;
int TaskGame_Tick(int state);

int main(void) {
    //TODO: initialize all your inputs and ouputs
    DDRC  = 0x20;
    PORTC = 0x1F;

    DDRB  = 0x2F;
    PORTB = 0x10;

    DDRD  = 0xFF;
    PORTD = 0x00;

    ADC_init();
    SPI_INIT();
    ST7735_init();
    
    Playfield_Init(playfield);

    SetScreen(BLACK);

    highScore = LoadHighScore();

    //TODO: Initialize the buzzer timer/pwm(timer1)
    TCCR1A |= (1 << WGM11) | (1 << COM1A1); //COM1A1 sets it to channel A
    TCCR1B |= (1 << WGM12) | (1 << WGM13) | (1 << CS11); //CS11 sets the prescaler to be 8

    //TODO: Initialize tasks here
    // e.g. 
    // tasks[0].period = ;
    // tasks[0].state = ;
    // tasks[0].elapsedTime = ;
    // tasks[0].TickFct = ;

    tasks[0].period = TASK1_PERIOD;
    tasks[0].state = TJS_Start;
    tasks[0].elapsedTime = TASK1_PERIOD;
    tasks[0].TickFct = &TaskJoyStick_Tick;

    tasks[1].period = TASK2_PERIOD;
    tasks[1].state = TD_Start;
    tasks[1].elapsedTime = TASK2_PERIOD;
    tasks[1].TickFct = &TaskDirection_Tick;

    tasks[2].period = TASK3_PERIOD;
    tasks[2].state = TB_Start;
    tasks[2].elapsedTime = TASK3_PERIOD;
    tasks[2].TickFct = &TaskButton_Tick;

    tasks[3].period = TASK4_PERIOD;
    tasks[3].state = TM_Start;
    tasks[3].elapsedTime = TASK4_PERIOD;
    tasks[3].TickFct = &TaskMusic_Tick;

    tasks[4].period = TASK5_PERIOD;
    tasks[4].state = TLCD_Start;
    tasks[4].elapsedTime = TASK5_PERIOD;
    tasks[4].TickFct = &TaskLCD_Tick;

    tasks[5].period = TASK6_PERIOD;
    tasks[5].state = TG_Start;
    tasks[5].elapsedTime = TASK6_PERIOD;
    tasks[5].TickFct = &TaskGame_Tick;

    lcd_init();

    TimerSet(GCD_PERIOD);
    TimerOn();

    while (1) {}

    return 0;
}

int TaskJoyStick_Tick(int state) {
  switch(state) {
    case TJS_Start:
      state = TJS_Active;
      break;
    case TJS_Active:
      state = TJS_Active;
      VRx = ADC_read(1);
      VRy = ADC_read(0);
      break;
    default:
      state = TJS_Start;
      break;
  }
  switch(state) {
    case TJS_Start:
      break;
    case TJS_Active:
      break;
    default:
      break;
  }
  return state;
}

int TaskDirection_Tick(int state) {
  switch(state) {
    case TD_Start:
      state = TD_Active;
      direction = REST;
      break;
    case TD_Active:
      state = TD_Active;
      if (VRy > 750 && VRx > 250 && VRx < 750) direction = UP;
      else if (VRy < 250 && VRx > 250 && VRx < 750) direction = DOWN;
      else if (VRx < 250 && VRy > 250 && VRy < 750) direction = LEFT;
      else if (VRx > 750 && VRy > 250 && VRy < 750) direction = RIGHT;
      else direction = REST;
      break;
    default:
      state = TD_Start;
      break;
  }
  switch(state) {
    case TD_Start:
      break;
    case TD_Active:
      break;
    default:
      break;
  }
  return state;
}

int TaskButton_Tick(int state) {
    switch(state) {
        case TB_Start:
            state = TB_Active;
            break;
        case TB_Active:
            state = TB_Active;
            StartButton = GetBit(PINC,3);
            ResetButton = GetBit(PINC,4);
            break;
        default:
            state = TB_Start;
            break;
    }
    switch(state) {
        case TB_Start:
            break;
        case TB_Active:
            break;
        default:
            break;
    }
    return state;
}

int TaskMusic_Tick(int state) {
    switch(state) {
        case TM_Start:
            state = TM_Wait;
            break;
        case TM_Wait:
            if (StartButton && !ResetButton) {
                state = TM_Play;
            } else {
                state = TM_Wait;
            }
            break;
        case TM_Play:
            if (ReachedTheTop() || (!StartButton && ResetButton)) {
                state = TM_Wait;
                StopMusic();
            } else {
                state = TM_Play;
                PlayMusic();
            }
            break;
        default:
            state = TM_Start;
            break;
    }
    switch(state) {
        case TM_Start:
            break;
        case TM_Wait:
            break;
        case TM_Play:
            break;
        default:
            break;
    }
    return state;
}

int TaskLCD_Tick(int state) {
    char scoreBuffer[4];
    switch(state) {
        case TLCD_Start:
            state =TLCD_Pause;
                lcd_clear();
                
                lcd_goto_xy(0, 0);
                lcd_write_str("High Score: ");
                sprintf(scoreBuffer, "%d", highScore);
                lcd_write_str(scoreBuffer);

                lcd_goto_xy(1, 0);
                lcd_write_str("Last Score: ");
                sprintf(scoreBuffer, "%d", currentScore);
                lcd_write_str(scoreBuffer);
            break;
        case TLCD_Play:
            if (ReachedTheTop() || (!StartButton && ResetButton)) {
                state = TLCD_Pause;
                lcd_clear();
                
                lcd_goto_xy(0, 0);
                lcd_write_str("High Score: ");
                sprintf(scoreBuffer, "%d", highScore);
                lcd_write_str(scoreBuffer);

                lcd_goto_xy(1, 0);
                lcd_write_str("Last Score: ");
                sprintf(scoreBuffer, "%d", currentScore);
                lcd_write_str(scoreBuffer);
            } else {
                state = TLCD_Play;

                lcd_goto_xy(0, 12);
                sprintf(scoreBuffer, "%d", currentScore);
                lcd_write_str(scoreBuffer);
            }
            break;
        case TLCD_Pause:
            if (StartButton && !ResetButton) {
                state = TLCD_Play;
                lcd_clear();
                lcd_goto_xy(0, 0);
                lcd_write_str("Your Score: ");
            } else {
                state = TLCD_Pause;
            }
            break;
        default:
            state = TLCD_Start;
            break;
    }
    switch(state) {
        case TLCD_Start:
            break;
        case TLCD_Play:
            break;
        case TLCD_Pause:
            break;
        default:
            break;
    }
    return state;
}

int TaskGame_Tick(int state) {
    switch(state) {
        case TG_Start:
            state = TG_Wait;
            break;
        case TG_Wait:
            if (StartButton && !ResetButton) {
                state = TG_Action;
                NewBlock();
            }
            UpdateScreen();
            break;
        case TG_Action:
            if (ReachedTheTop() || (!StartButton && ResetButton)) {
                state = TG_Wait;
                ClearPlayfield(playfield);
                UpdateScreen();
                currentScore = 0;
            } else { // added else
                if (direction == LEFT) UpdatePlayfield(-1);
                else if (direction == RIGHT) UpdatePlayfield(1);
                else UpdatePlayfield(0);
                UpdateScreen();
            }
            
            break;
        default:
            state = TG_Start;
            break;
    }
    switch(state) {
        case TG_Start:
            break;
        case TG_Wait:
            break;
        case TG_Action:
            break;
        default:
            break;
    }
    return state;
}