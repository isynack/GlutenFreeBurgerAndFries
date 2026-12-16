#include <xc.h>
#include <stdint.h>
#include "input.h"
#include "input_pins.h"

// Latest ADC joystick readings
static volatile uint16_t s_joystick_x = 512;
static volatile uint16_t s_joystick_y = 512;

// Independent debounce state for each button
typedef struct {
    uint16_t pending;
    uint16_t stable;
    uint16_t last_change;
    uint16_t waiting;
} ButtonState;

static volatile ButtonState s_joystick_sw;
static volatile ButtonState s_button1;
static volatile ButtonState s_button2;

// Record a button transition
static void button_edge(volatile ButtonState *button, uint16_t state) {
    button->pending = state;
    button->last_change = TMR2;
    button->waiting = 1;
}

// Update the debounced state without blocking
static void button_update(volatile ButtonState *button, uint16_t now) {
    if (button->waiting) {
        uint16_t elapsed = (uint16_t)(now - button->last_change);
        if (elapsed >= DEBOUNCE_TICKS) {
            button->stable = button->pending;
            button->waiting = 0;
        }
    }
}

// Initialize button state
static void button_init(volatile ButtonState *button, uint16_t state) {
    button->pending = state;
    button->stable = state;
    button->last_change = TMR2;
    button->waiting = 0;
}

// ADC interrupt, update both joystick axes
void __attribute__((interrupt, no_auto_psv))
_ADC1Interrupt(void) {
    s_joystick_x = ADC1BUF0;
    s_joystick_y = STICK_MAX - ADC1BUF1;
    IFS0bits.AD1IF = 0;
}

// IC1 interrupt, joystick switch
void __attribute__((interrupt, no_auto_psv))
_IC1Interrupt(void) {
    IFS0bits.IC1IF = 0;
    for (uint16_t i = 0; i < 4u; i++) {
        if (!IC1CONbits.ICBNE)
            break;
        (void)IC1BUF;
    }
    button_edge(&s_joystick_sw, !JOYSTICK_SW_PORT);
}

// IC2 interrupt, button 1
void __attribute__((interrupt, no_auto_psv))
_IC2Interrupt(void) {
    IFS0bits.IC2IF = 0;
    for (uint16_t i = 0; i < 4u; i++) {
        if (!IC2CONbits.ICBNE)
            break;
        (void)IC2BUF;
    }
    button_edge(&s_button1, !BUTTON1_PORT);
}

// IC3 interrupt, button 2
void __attribute__((interrupt, no_auto_psv))
_IC3Interrupt(void) {
    IFS2bits.IC3IF = 0;
    for (uint16_t i = 0; i < 4u; i++) {
        if (!IC3CONbits.ICBNE)
            break;
        (void)IC3BUF;
    }
    button_edge(&s_button2, !BUTTON2_PORT);
}

// Configure Timer for button debounce timing
static void input_timer_init(void) {
    T2CON = 0;
    TMR2 = 0;
    PR2 = 0xFFFF;
    T2CONbits.TCS = 0;
    T2CONbits.TCKPS = 0b11;
    IEC0bits.T2IE = 0;
    IFS0bits.T2IF = 0;
    T2CONbits.TON = 1;
}

// Configure Input Capture for all three buttons
static void input_capture_init(void) {
    IEC0bits.IC1IE = 0;
    IEC0bits.IC2IE = 0;
    IEC2bits.IC3IE = 0;
    IC1CON = 0;
    IC2CON = 0;
    IC3CON = 0;

    __builtin_write_OSCCONL(OSCCON & 0xBF);
    RPINR7bits.IC1R = JOYSTICK_SW_RP;
    RPINR7bits.IC2R = BUTTON1_RP;
    RPINR8bits.IC3R = BUTTON2_RP;

    __builtin_write_OSCCONL(OSCCON | 0x40);

    // Initialize active-low button states
    button_init(&s_joystick_sw, !JOYSTICK_SW_PORT);
    button_init(&s_button1, !BUTTON1_PORT);
    button_init(&s_button2, !BUTTON2_PORT);

    // Use Timer2 and interrupt on every capture
    IC1CONbits.ICTMR = 1;
    IC1CONbits.ICI = 0;
    IPC0bits.IC1IP = 4;

    IC2CONbits.ICTMR = 1;
    IC2CONbits.ICI = 0;
    IPC1bits.IC2IP = 4;

    IC3CONbits.ICTMR = 1;
    IC3CONbits.ICI = 0;
    IPC9bits.IC3IP = 4;

    // Capture both rising and falling edges
    IC1CONbits.ICM = 0b001;
    IC2CONbits.ICM = 0b001;
    IC3CONbits.ICM = 0b001;

    IFS0bits.IC1IF = 0;
    IFS0bits.IC2IF = 0;
    IFS2bits.IC3IF = 0;

    IEC0bits.IC1IE = 1;
    IEC0bits.IC2IE = 1;
    IEC2bits.IC3IE = 1;
}

// Configure automatic ADC channel scanning
static void input_adc_init(void) {
    IEC0bits.AD1IE = 0;
    AD1CON1bits.ADON = 0;

    AD1CON1 = 0;
    AD1CON2 = 0;
    AD1CON3 = 0;
    AD1CHS = 0;
    AD1CSSL = 0;

    // Automatic sampling and conversion
    AD1CON1bits.FORM = 0;
    AD1CON1bits.SSRC = 0b111;
    AD1CON1bits.ASAM = 1;

    // Scan both joystick channels
    AD1CON2bits.VCFG = 0;
    AD1CON2bits.CSCNA = 1;
    AD1CON2bits.SMPI = 1;
    AD1CON2bits.BUFM = 0;
    AD1CON2bits.ALTS = 0;

    AD1CSSL = INPUT_ANALOG_MASK;

    // ADC timing
    AD1CON3bits.ADRC = 0;
    AD1CON3bits.ADCS = 15;
    AD1CON3bits.SAMC = 16;

    // Enable ADC interrupts
    IPC3bits.AD1IP = 4;
    IFS0bits.AD1IF = 0;
    IEC0bits.AD1IE = 1;

    AD1CON1bits.ADON = 1;
}

// Initialize the hardware input driver
void input_init(void) {
    JOYSTICK_X_TRIS = 1;
    JOYSTICK_Y_TRIS = 1;

    JOYSTICK_SW_TRIS = 1;
    BUTTON1_TRIS = 1;
    BUTTON2_TRIS = 1;

    AD1PCFG &= (uint16_t)~INPUT_ANALOG_MASK;
    AD1PCFG |= INPUT_DIGITAL_MASK;

    JOYSTICK_SW_PULLUP = 1;
    BUTTON1_PULLUP = 1;
    BUTTON2_PULLUP = 1;

    input_timer_init();
    input_capture_init();
    input_adc_init();
}

// Return the current debounced button bitmask
uint16_t input_read_buttons(void) {
    uint16_t buttons = 0;

    uint16_t ic1_enabled = IEC0bits.IC1IE;
    uint16_t ic2_enabled = IEC0bits.IC2IE;
    uint16_t ic3_enabled = IEC2bits.IC3IE;

    // Protect shared button states during the update
    IEC0bits.IC1IE = 0;
    IEC0bits.IC2IE = 0;
    IEC2bits.IC3IE = 0;

    uint16_t now = TMR2;

    button_update(&s_joystick_sw, now);
    button_update(&s_button1, now);
    button_update(&s_button2, now);

    if (s_joystick_sw.stable)
        buttons |= BTN_USE;

    if (s_button1.stable)
        buttons |= BTN_FIRE;

    if (s_button2.stable)
        buttons |= BTN_STRAFE;

    IEC0bits.IC1IE = ic1_enabled;
    IEC0bits.IC2IE = ic2_enabled;
    IEC2bits.IC3IE = ic3_enabled;

    return buttons;
}

// Return the latest available input without waiting
void platform_get_input(PlatformInput *input) {

    uint16_t adc_interrupt_enabled = IEC0bits.AD1IE;
    // Copy both axes from the same ADC update
    IEC0bits.AD1IE = 0;

    input->stick_x = s_joystick_x;
    input->stick_y = s_joystick_y;

    IEC0bits.AD1IE = adc_interrupt_enabled;

    input->buttons = input_read_buttons();
}