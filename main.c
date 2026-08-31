// ------------------------------------------------------------------
// Automated Wire Cutter - Advanced UI, E-Stop, & Single Decimal Logic
// ------------------------------------------------------------------

// CLOCK REGISTERS
#define RCGC_GPIO_R         (*((volatile unsigned int *)0x400FE608))
#define GPIO_PORTA_CLOCK_EN 0x01
#define GPIO_PORTB_CLOCK_EN 0x02
#define GPIO_PORTC_CLOCK_EN 0x04
#define GPIO_PORTE_CLOCK_EN 0x10

// Constant Values for Delay
#define SYSTEM_CLOCK_FREQUENCY  16000000  
#define DELAY_VALUE             SYSTEM_CLOCK_FREQUENCY/16 

// PORT A REGISTERS (LCD Control: PA2=RS, PA3=EN)
#define GPIO_PORTA_DIR_R    (*((volatile unsigned int *)0x40004400))
#define GPIO_PORTA_AFSEL_R  (*((volatile unsigned int *)0x40004420))
#define GPIO_PORTA_DEN_R    (*((volatile unsigned int *)0x4000451C))
#define GPIO_PORTA_DATA_R   (*((volatile unsigned int *)0x400043FC))

// PORT B REGISTERS (LCD Data: PB4-PB7 | Stepper: PB0=PUL, PB1=DIR | Servo: PB2)
#define GPIO_PORTB_DIR_R    (*((volatile unsigned int *)0x40005400))
#define GPIO_PORTB_AFSEL_R  (*((volatile unsigned int *)0x40005420))
#define GPIO_PORTB_DEN_R    (*((volatile unsigned int *)0x4000551C))
#define GPIO_PORTB_DATA_R   (*((volatile unsigned int *)0x400053FC))
    
// PORT C REGISTERS - Keypad Columns (PC4-PC7) - Inputs with Pull-ups
#define GPIO_PORTC_DATA_R   (*((volatile unsigned long *)0x400063FC)) 
#define GPIO_PORTC_DIR_R    (*((volatile unsigned long *)0x40006400))
#define GPIO_PORTC_DEN_R    (*((volatile unsigned long *)0x4000651C))
#define GPIO_PORTC_AFSEL_R  (*((volatile unsigned int *)0x40006420))
#define GPIO_PORTC_PUR_R    (*((volatile unsigned long *)0x40006510))
#define GPIO_PORTC_MASK     0xF0        

// PORT E REGISTERS - Keypad Rows (PE0-PE3) - Outputs
#define GPIO_PORTE_DATA_R   (*((volatile unsigned long *)0x400243FC)) 
#define GPIO_PORTE_DIR_R    (*((volatile unsigned long *)0x40024400))
#define GPIO_PORTE_DEN_R    (*((volatile unsigned long *)0x4002451C))
#define GPIO_PORTE_AFSEL_R  (*((volatile unsigned int *)0x40024420))
#define GPIO_PORTE_MASK     0x0F        

// PORT E ANALOG OVERRIDE REGISTERS
#define GPIO_PORTE_AMSEL_R  (*((volatile unsigned long *)0x40024528))
#define GPIO_PORTE_PCTL_R   (*((volatile unsigned long *)0x4002452C))

// PIN CONNECTIONS
#define RS  0x04      // PA2
#define EN  0x08      // PA3
#define PB2 0x04      // Servo Control Pin

// MENU STATE DEFINITIONS
#define STATE_UNIT      1
#define STATE_LENGTH    2
#define STATE_QUANTITY  3
#define STATE_READY     4
#define STATE_CUTTING   5

// Global Variables
volatile unsigned long i;
char selected_unit = 0;       
float target_length = 0.0;       
unsigned int target_quantity = 0; 

// Track servo position globally (Startup at 200 deg for wider clearance)
int current_servo_pulse = 2722; 

// FUNCTION DECLARATIONS
void delay_ms(unsigned int time);
void Delay_us(unsigned int us);
int delay_estop(int ms);
void PA_init(void);
void PB_init(void);
void PC_digital_input_init(void);
void PE_digital_output_init(void);
void lcd_enable(void);
void lcd_send4(unsigned char data);
char keypad_scan(void);
int check_estop_quick(void);
void lcd_command(unsigned char cmd);
void lcd_data(unsigned char data);
void lcd_init(void);
void lcd_string(char *str);
void lcd_print_number(unsigned int num);
int get_numeric_input(char* buffer, int allow_decimal);
float string_to_float(char* str);
int feedWire(float length_mm, int direction);
int openCutter(void);
int cutWire(void);

// Lookup Table (A=Enter, B=Backspace, C=Clear, D=E-Stop, *=Back, #=Decimal)
unsigned char LookupTable[4][4] = {
    {'1','2','3','A'},
    {'4','5','6','B'},
    {'7','8','9','C'},
    {'*','0','#','D'}
};

// ==========================================
// MAIN EXECUTION (THE STATE MACHINE)
// ==========================================
int main() {
    int current_state = STATE_UNIT;
    char key;
    int current_cut;
    int estop_triggered = 0;
    int input_status;
    float feed_amount_mm, min_len, max_len;
    
    // Persistent Text Buffers
    char len_str[10] = "";
    char qty_str[10] = "";
    
    delay_ms(100); 
    PA_init(); PB_init(); PC_digital_input_init(); PE_digital_output_init();
    lcd_init();
    
    // Initialize cutter to exactly 200 degrees open position on startup
    openCutter(); 
    
    while(1) { 
        if (current_state == STATE_UNIT) {
            lcd_command(0x01); 
            lcd_command(0x80); lcd_string("Select Unit:");
            lcd_command(0xC0); lcd_string("1-mm  2-in");
            
            while(1) {
                key = keypad_scan();
                if (key == '1') {
                    selected_unit = 'M'; 
                    lcd_command(0x01); lcd_string("Unit: mm");
                    delay_ms(1000);
                    current_state = STATE_LENGTH; 
                    break;
                } else if (key == '2') {
                    selected_unit = 'I'; 
                    lcd_command(0x01); lcd_string("Unit: inches");
                    delay_ms(1000);
                    current_state = STATE_LENGTH; 
                    break;
                }
            }
        }
        else if (current_state == STATE_LENGTH) {
            lcd_command(0x01);
            lcd_command(0x80); lcd_string("Enter Length:");
            lcd_command(0xC0);
            if(selected_unit == 'M') lcd_string("(mm): "); else lcd_string("(in): ");
            
            input_status = get_numeric_input(len_str, 1);
            
            if (input_status == -1) { current_state = STATE_UNIT; } 
            else if (input_status == -2) { current_state = STATE_UNIT; } 
            else if (input_status == 1) {
                target_length = string_to_float(len_str);
                min_len = (selected_unit == 'M') ? 6.0 : 0.2;
                max_len = (selected_unit == 'M') ? 305.0 : 12.0;
                
                if (target_length < min_len || target_length > max_len) {
                    lcd_command(0x01);
                    lcd_command(0x80); lcd_string("Out of Bounds!");
                    if(selected_unit == 'M') { lcd_command(0xC0); lcd_string("6.0 to 305.0 mm"); }
                    else { lcd_command(0xC0); lcd_string("0.2 to 12.0 in"); }
                    delay_ms(2500);
                } else {
                    lcd_command(0x01); lcd_string("Length Saved!"); delay_ms(1000);
                    current_state = STATE_QUANTITY; 
                }
            }
        }
        else if (current_state == STATE_QUANTITY) {
            lcd_command(0x01);
            lcd_command(0x80); lcd_string("Enter Quantity:");
            lcd_command(0xC0); lcd_string("Pcs: ");
            
            input_status = get_numeric_input(qty_str, 0);
            
            if (input_status == -1) { current_state = STATE_LENGTH; } 
            else if (input_status == -2) { current_state = STATE_UNIT; }
            else if (input_status == 1) {
                target_quantity = (unsigned int)string_to_float(qty_str);
                if (target_quantity == 0) {
                    lcd_command(0x01); lcd_string("Min Qty is 1!"); delay_ms(1500);
                } else {
                    current_state = STATE_READY; 
                }
            }
        }
        else if (current_state == STATE_READY) {
            lcd_command(0x01);
            lcd_command(0x80); lcd_string("Ready to Cut!");
            lcd_command(0xC0); lcd_string("A:Start *:Back");
            
            while(1) {
                key = keypad_scan();
                if(key == 'A') {
                    current_state = STATE_CUTTING;
                    break;
                } else if (key == '*') {
                    current_state = STATE_QUANTITY;
                    break;
                } else if (key == 'D') {
                    current_state = STATE_UNIT; 
                    break;
                }
            }
        }
        else if (current_state == STATE_CUTTING) {
            lcd_command(0x01);
            estop_triggered = 0;
            if(openCutter() == 1) estop_triggered = 1; 
            delay_ms(500);
            
            if(selected_unit == 'I') { feed_amount_mm = target_length * 25.4; } 
            else { feed_amount_mm = target_length; }

            for(current_cut = 1; current_cut <= target_quantity; current_cut++) {
                if(estop_triggered) break;

                lcd_command(0x80); lcd_string("Cutting...");
                lcd_command(0xC0); lcd_string("Pcs: ");
                lcd_print_number(current_cut); lcd_string("/"); lcd_print_number(target_quantity);
                
                if(feedWire(feed_amount_mm, 1) == 1) { estop_triggered = 1; break; }
                if(delay_estop(1000) == 1) { estop_triggered = 1; break; } 
                if(cutWire() == 1) { estop_triggered = 1; break; }
            }
            
            if(estop_triggered) {
                lcd_command(0x01); lcd_command(0x80); lcd_string("E-STOP ACTIVATED");
                lcd_command(0xC0); lcd_string("Motors Halted."); delay_ms(3000);
            } else {
                lcd_command(0x01); lcd_command(0x80); lcd_string("Job Complete!");
                delay_ms(2500);
            }
            
            len_str[0] = '\0'; qty_str[0] = '\0';
            target_length = 0; target_quantity = 0;
            current_state = STATE_UNIT; 
        }
    }
}

float string_to_float(char* str) {
    float res = 0.0;
    float fraction = 1.0;
    int decimal_found = 0;
    
    while(*str) {
        if(*str == '.') {
            decimal_found = 1;
        } else {
            if(!decimal_found) {
                res = (res * 10.0) + (*str - '0');
            } else {
                fraction /= 10.0;
                res += (*str - '0') * fraction;
            }
        }
        str++;
    }
    return res;
}

int get_numeric_input(char* buffer, int allow_decimal) {
    char key;
    int idx = 0;
    int has_decimal = 0;
    int decimal_digits = 0; 
    
    while(buffer[idx] != '\0') {
        if(buffer[idx] == '.') {
            has_decimal = 1;
        } else if (has_decimal) {
            decimal_digits++;
        }
        lcd_data(buffer[idx]);
        idx++;
    }
    
    while(1) {
        key = keypad_scan();
        if (key != 0) {
            if (key >= '0' && key <= '9') { 
                if(idx < 8) {
                    if(has_decimal && decimal_digits >= 1) {
                        // Ignore key press
                    } else {
                        buffer[idx++] = key; buffer[idx] = '\0'; 
                        lcd_data(key);
                        if(has_decimal) decimal_digits++;
                    }
                }
            } 
            else if (key == '#' && allow_decimal && !has_decimal) { 
                if(idx < 8) {
                    buffer[idx++] = '.'; buffer[idx] = '\0';
                    has_decimal = 1; decimal_digits = 0;
                    lcd_data('.');
                }
            }
            else if (key == 'A') {                  
                if(idx == 0 || (idx == 1 && buffer[0] == '.')) return 0;
                return 1;
            }
            else if (key == 'B') { 
                if(idx > 0) {
                    idx--;
                    if(buffer[idx] == '.') {
                        has_decimal = 0; 
                        decimal_digits = 0;
                    } else if (has_decimal) {
                        decimal_digits--;
                    }
                    buffer[idx] = '\0';
                    lcd_command(0x10); lcd_data(' '); lcd_command(0x10); 
                }
            }
            else if (key == 'C') {
                while(idx > 0) {
                    idx--;
                    lcd_command(0x10); lcd_data(' '); lcd_command(0x10);
                }
                buffer[0] = '\0'; has_decimal = 0; decimal_digits = 0;
            }
            else if (key == '*') { return -1; } 
            else if (key == 'D') { return -2; } 
        }
    }
}

int check_estop_quick(void) {
    GPIO_PORTE_DATA_R = ~(1<<3) & GPIO_PORTE_MASK; 
    for(int wait=0; wait<10; wait++); 
    if((GPIO_PORTC_DATA_R & 0x80) == 0) { return 1; }
    return 0;
}

int delay_estop(int ms) {
    int chunks = ms / 10; 
    for(int c = 0; c < chunks; c++) {
        if(check_estop_quick()) return 1; 
        delay_ms(10);
    }
    return 0;
}

// ==========================================
// HARDWARE DRIVER FUNCTIONS (MULTI-PECK LAB LOGIC)
// ==========================================

int feedWire(float length_mm, int direction) {
    int x; int speed_delay_ms = 1; 
    int steps = (int)(length_mm * 10.0);
    
    if(direction == 1) GPIO_PORTB_DATA_R |= 0x02;      
    else GPIO_PORTB_DATA_R &= ~0x02;     
    
    for(x = 0; x < steps; x++) {
        if(check_estop_quick()) return 1; 
        GPIO_PORTB_DATA_R |= 0x01;      
        delay_ms(speed_delay_ms);             
        GPIO_PORTB_DATA_R &= ~0x01;     
        delay_ms(speed_delay_ms);             
    }
    return 0;
}

// MODIFIED: Sweeps pulse up to 2722us (Exactly 200 Degrees for more clearance)
int openCutter(void) {
    if(current_servo_pulse >= 2722) return 0;
    
    while(current_servo_pulse < 2722) {
        if(check_estop_quick()) return 1; 
        
        current_servo_pulse += 15; 
        if(current_servo_pulse > 2722) current_servo_pulse = 2722;
        
        GPIO_PORTB_DATA_R |= PB2;    
        Delay_us(current_servo_pulse);               
        GPIO_PORTB_DATA_R &= ~PB2;   
        Delay_us(20000 - current_servo_pulse); // Perfect 20ms period          
    }
    return 0;
}

// MODIFIED: Dynamic Multi-Bite "Peck-Cutting" Logic
int cutWire(void) {
    int hold, peck;
    int num_bites = 3; // Specify the exact number of bites here!
    
    // --- 1. THE SQUEEZE --- 
    // Sweep the blade down smoothly until it rests firmly on the wire
    while(current_servo_pulse > 700) {
        if(check_estop_quick()) return 1; 
        
        current_servo_pulse -= 10; 
        if(current_servo_pulse < 700) current_servo_pulse = 700;
        
        GPIO_PORTB_DATA_R |= PB2;    
        Delay_us(current_servo_pulse);               
        GPIO_PORTB_DATA_R &= ~PB2;   
        Delay_us(20000 - current_servo_pulse);         
    }
    
    // --- 2. THE MULTI-BITE LOOP ---
    for(peck = 0; peck < num_bites; peck++) {
        
        // A. THE BITE (Max Force Jerk)
        current_servo_pulse = 400; // Instantly jump to max closed
        for(hold = 0; hold < 25; hold++) { // Hold max force for ~0.5 seconds
            if(check_estop_quick()) return 1; 
            GPIO_PORTB_DATA_R |= PB2;    
            Delay_us(current_servo_pulse);               
            GPIO_PORTB_DATA_R &= ~PB2;   
            Delay_us(20000 - current_servo_pulse); 
        }

        // B. THE RELEASE (Clear the groove)
        // We only want to release if this isn't the absolute final bite
        if (peck < (num_bites - 1)) {
            current_servo_pulse = 1000; // Retract the blade slightly
            for(hold = 0; hold < 15; hold++) { // Hold partial open for ~0.3 seconds
                if(check_estop_quick()) return 1; 
                GPIO_PORTB_DATA_R |= PB2;    
                Delay_us(current_servo_pulse);               
                GPIO_PORTB_DATA_R &= ~PB2;   
                Delay_us(20000 - current_servo_pulse); 
            }
        }
    }
    
    // --- 3. RETURN TO START ---
    // Return blade back to the 200 degree open position
    if(openCutter() == 1) return 1; 
    return 0;
}

void delay_ms(unsigned int time) {
    unsigned volatile long target_delay = (DELAY_VALUE / 500) * time;
    for (unsigned volatile long k = 0; k < target_delay; k++);
}

void Delay_us(unsigned int us) {
    unsigned volatile long iterations = us * 2;
    for (unsigned volatile long k = 0; k < iterations; k++);
}

void lcd_enable() {
    GPIO_PORTA_DATA_R |= EN; delay_ms(1);
    GPIO_PORTA_DATA_R &= ~EN; delay_ms(1);
}

void lcd_send4(unsigned char data) {
    GPIO_PORTB_DATA_R &= ~(0xF0);         
    GPIO_PORTB_DATA_R |= (data & 0xF0);   
    lcd_enable();
}

void lcd_command(unsigned char cmd) {
    GPIO_PORTA_DATA_R &= ~RS;
    lcd_send4(cmd & 0xF0);
    lcd_send4((cmd << 4) & 0xF0);
    delay_ms(2); 
}

void lcd_data(unsigned char data) {
    GPIO_PORTA_DATA_R |= RS;
    lcd_send4(data & 0xF0);
    lcd_send4((data << 4) & 0xF0);
    delay_ms(2);
}

void lcd_init() {
    delay_ms(150); 
    GPIO_PORTA_DATA_R &= ~RS;
    lcd_send4(0x30); delay_ms(5);
    lcd_send4(0x30); delay_ms(1);
    lcd_send4(0x30); delay_ms(1);
    lcd_send4(0x20); delay_ms(1);
    lcd_command(0x28); lcd_command(0x0C); 
    lcd_command(0x01); delay_ms(5);
    lcd_command(0x06); 
}

void lcd_string(char *str) {
    while(*str) { lcd_data(*str++); }
}

void lcd_print_number(unsigned int num) {
    char buf[6]; int idx = 0;
    if(num == 0) { lcd_data('0'); return; }
    while(num > 0) { buf[idx++] = (num % 10) + '0'; num /= 10; }
    for(int k = idx-1; k >= 0; k--) { lcd_data(buf[k]); }
}

void PA_init() {
    RCGC_GPIO_R |= GPIO_PORTA_CLOCK_EN; for(i=0; i<3; i++);
    GPIO_PORTA_AFSEL_R &= ~(0x0C); GPIO_PORTA_DEN_R |= 0x0C; GPIO_PORTA_DIR_R |= 0x0C;
}

void PB_init() {
    RCGC_GPIO_R |= GPIO_PORTB_CLOCK_EN; for(i=0; i<3; i++);
    GPIO_PORTB_AFSEL_R &= ~(0xF7); GPIO_PORTB_DEN_R |= 0xF7; GPIO_PORTB_DIR_R |= 0xF7;      
}

void PC_digital_input_init(){
    RCGC_GPIO_R |= GPIO_PORTC_CLOCK_EN; for(i=0; i<3; i++); 
    GPIO_PORTC_DEN_R |= GPIO_PORTC_MASK; GPIO_PORTC_AFSEL_R &= ~GPIO_PORTC_MASK;
    GPIO_PORTC_DIR_R &= ~GPIO_PORTC_MASK; GPIO_PORTC_PUR_R |= GPIO_PORTC_MASK;  
}

void PE_digital_output_init(){
    RCGC_GPIO_R |= GPIO_PORTE_CLOCK_EN; for(i=0; i<3; i++); 
    GPIO_PORTE_AMSEL_R &= ~GPIO_PORTE_MASK; GPIO_PORTE_PCTL_R &= ~0x0000FFFF;         
    GPIO_PORTE_DEN_R |= GPIO_PORTE_MASK; GPIO_PORTE_AFSEL_R &= ~GPIO_PORTE_MASK;
    GPIO_PORTE_DIR_R |= GPIO_PORTE_MASK; 
}

char keypad_scan(void) {
    unsigned char r, c;
    for(r = 0; r < 4; r++) { 
        GPIO_PORTE_DATA_R = ~(1 << r) & GPIO_PORTE_MASK;
        delay_ms(1); 
        for(c = 0; c < 4; c++) { 
            if((GPIO_PORTC_DATA_R & (1 << (c + 4))) == 0) {
                delay_ms(20); 
                if((GPIO_PORTC_DATA_R & (1 << (c + 4))) == 0) {
                    while((GPIO_PORTC_DATA_R & (1 << (c + 4))) == 0); 
                    return LookupTable[r][c]; 
                }
            }
        }
    }
    return 0; 
}