#include <LiquidCrystal.h>

LiquidCrystal lcd(8, 9, 4, 5, 6, 7);        // select the pins used on the LCD panel

// DEBUG master_switch
#define debugmode false


// UI variables
bool infinitymode = false;  // Infinite pulses
unsigned long tepTimer;
unsigned int val;                             // variable to store the value coming from the analog pin
byte button;                          // 5 - nothing, 4 - select, 3 - left, 2 - down, 1 - up, 0 - right
byte cursorind = 8;                   // 1 - Pulse width, 2 - Pulse cycle, 3 - Pulses per train, 4 - Train cycle, 5 - Number of trains, 6 - Delay, 7 - RNG window, 8 - Summary/Start
const byte maxcursorind = 8;
bool showinstruction = true; // Show instructions or not

// Output variables
const byte pin = A5; // Pulse output
const byte pin_train = A4; // Digital signal for when each train starts

// Train variables
unsigned int pulsewidth = 10; // in millisecs
unsigned int pulsecycle = 50; // in millisecs (20 Hz)
unsigned int trainsig_width = 5; // in millisecs
byte pulsenum = 40; // in integers (2 s)
unsigned long traincycle = 120000; // in millisecs, base value; RNG adds 0 to rngmax
unsigned int trainnum = 15; // in integers
unsigned long traindelay = 120000; // in millisecs, base value; RNG adds 0 to rngmax

// RNG: random time added to the train cycle (each train) and the train delay (each run)
const byte pin_seed = A3; // Unconnected analog pin, read for noise to seed the RNG
unsigned long rngmax = 10000; // in millisecs, added time is uniform in [0, rngmax]. Set in menu.
unsigned long traincycle_eff = traincycle; // train cycle actually in use (base + RNG)
unsigned long traindelay_eff = traindelay; // train delay actually in use (base + RNG)

// Train increments
unsigned int pulsewidthinc = 10; // in millisecs
unsigned int pulsecycleinc = 10; // in millisecs
byte pulsenuminc = 1; // in integers
unsigned long traincycleinc1 = 1000; // in millisecs
unsigned long traincycleinc2 = 10000; // in millisecs
byte trainnuminc = 1; // in integers
unsigned long traindelayinc1 = 1000; // in milliseconds
unsigned long traindelayinc2 = 10000; // in milliseconds
unsigned long rnginc = 1000; // in milliseconds

// Runningtrain variables
byte pulseremain;
unsigned int trainremain; // same type as trainnum, a byte would wrap above 255 trains
bool pulseon = false;
bool trainon = false;
bool delayon = false;
bool firsttrain = false; // Fire off the first train when delay is done
bool traindone = false;
bool trainsigon = false;


// Pulse time variables
unsigned long t1, t0train, tnowtrain, t0delay, tnowdelay;
// Pulse timing is done in microseconds. Pulse starts are scheduled on a fixed grid,
// so the latency of one pulse never shifts the next one.
unsigned long tnextpulse; // micros() when the next pulse is due
unsigned long tpulseoff;  // micros() when the current pulse ends
const unsigned long lcdguard = 5000; // in microsecs, no LCD writes this close to a pulse edge or train start

// Button buffer
unsigned long startbuttonhold = 2000; // in millisecs
unsigned long startbuttondowntime, startbuttoncurrenttime;
bool startbuttondown = false;
bool holdhandled = false; // This hold already did its action; wait for release
bool leftbuttondown = false;
bool rightbuttondown = false;
bool upbuttondown = false;
bool downbuttondown = false;

// Button noise
/*
byte buttonreads = 3; // Number of button reads before output. Remove button jitter.
byte i; // For the same purpos as above
byte buttongoodreads = 0;
unsigned int val0;
*/

void setup(){
  // LCD
  lcd.begin(16, 2);                       // start the library

  // Pin
  pinMode(pin, OUTPUT);
  pinMode(pin_train, OUTPUT);

  // Serial
  if (debugmode){
    Serial.begin(9600);
    Serial.print("Pulse width (ms): ");
    Serial.println(pulsewidth);
    Serial.print("Pulse cycle (ms): ");
    Serial.println(pulsecycle);
    Serial.print("Pulses per train: ");
    Serial.println(pulsenum);
    Serial.print("Train cycle (s): ");
    Serial.println(traincycle/1000);
    Serial.print("Number of trains: ");
    Serial.println(trainnum);
    Serial.print("Train delay (s): ");
    Serial.println(traindelay/1000);
    Serial.print("Train pulse width (ms): ");
    Serial.println(trainsig_width);
  }
  // print train info
  /*
  lcd.setCursor(0, 0);                   // set the LCD cursor   position
  lcd.print(pulsewidth);
  lcd.print("-");
  lcd.print(pulsecycle);
  lcd.print("x");       
  lcd.print(pulsenum);
  lcd.print(" ");
  lcd.print(traincycle/1000);
  lcd.print("x");
  lcd.print(trainnum);
  */
  // Initialize
  lcd.setCursor(0, 0); 
  lcd.print("Initializing...");

  // Instructions
  if (showinstruction){
    lcd.setCursor(0, 0);
    lcd.print("Hold select ");
    lcd.print(startbuttonhold/1000);
    lcd.print("s  ");
    lcd.setCursor(0, 1);
    lcd.print("to start anytime");
    delay(1000);
  }
  // Time
  t0train = millis();
  t0delay = millis();

  // Reset
  pulseremain = 0;
  trainremain = 0;
}

void loop(){
  // Time
  t1 = millis();
  tnowtrain = t1 - t0train;
  tnowdelay = t1 - t0delay;

  dotrain();
  
  // Input
  val = analogRead(0);        // read the analog in value:
  button = val / 200;       // 5 - nothing, 4 - select, 3 - left, 2 - down, 1 - up, 0 - right

  // Settings can only be edited while idle, so an edit is never silently ignored by a run in progress
  if (!trainon && !delayon){
    parsemenu();
  }
  parsehold();
  
  // The LCD is slow (about 2 ms per refresh), so while a train is running it is only
  // updated when no pulse edge or train start is about to happen.
  if((millis() - tepTimer > 300) && lcdsafe()){         // output a temperature value per 500ms
    if (!trainon && !delayon){
      drawmenu();
    }
    else{
      drawactive();
    }
    tepTimer = millis();
    drawhold();
  }
  
}

void seedrng(void){
  // Mix the noisy low bits of many reads of the floating pin into one seed
  unsigned long seed = 0;
  for (byte i = 0; i < 32; i++){
    seed = (seed << 1) ^ (seed >> 31) ^ (analogRead(pin_seed) & 1);
    delayMicroseconds(100);
  }
  randomSeed(seed);
}

bool lcdsafe(void){
  if (!trainon){
    return true;
  }
  unsigned long us = micros();
  if (pulseon && ((long)(tpulseoff - us) < (long)lcdguard)){
    return false; // pulse is about to end
  }
  if (!pulseon && (pulseremain > 0) && ((long)(tnextpulse - us) < (long)lcdguard)){
    return false; // pulse is about to start
  }
  if ((trainremain > 0) && !firsttrain && ((long)(traincycle_eff - tnowtrain) < 6)){
    return false; // train is about to start
  }
  return true;
}

void dotrain(void){
  // Delay is on 
  if ((tnowdelay >= traindelay_eff) && (delayon == true)){
    // Delay is done
    delayon = false;
    trainon = true;
    t0train = millis();
    trainremain = trainnum;
    firsttrain = true; // Fire off first train no matter what
    if (debugmode){
      Serial.print("Train is starting at (s): ");
      Serial.println(t1/1000);
    }
  }
  
  unsigned long us = micros();

  // LED off
  if ((pulseon == true) && ((long)(us - tpulseoff) >= 0)){
    pulseon = false;
    digitalWrite(13, LOW);
    digitalWrite(pin, LOW);
    if (pulseremain  == 0){
      if (trainremain == 0){
        traindone = true;
        if (debugmode){
          Serial.print("Train is done at T = ");
          Serial.println(t1/1000);
        }
      }
    }
  }

  // LED on
  if ((pulseon == false) && (pulseremain > 0) && (trainon == true) && ((long)(us - tnextpulse) >= 0)){
    pulseremain = pulseremain - 1;
    pulseon = true;
    tpulseoff = us + (unsigned long)pulsewidth * 1000UL;
    tnextpulse = tnextpulse + (unsigned long)pulsecycle * 1000UL;
    digitalWrite(13, HIGH);
    digitalWrite(pin, HIGH);

    if (debugmode){
      Serial.print("Pulse at ms = ");
      Serial.print(millis());
      Serial.print(" ");
      Serial.print(pulseremain);
      Serial.println(" pulses left.");
    }
  }

  // Train
  if (((tnowtrain >= traincycle_eff) || firsttrain) && (trainremain > 0) && (trainon == true)){
    if (!infinitymode){
      trainremain = trainremain - 1;
    }
    t0train = t1;
    pulseremain = pulsenum;
    tnextpulse = micros(); // first pulse of the train is due right away

    // Draw the random wait until the next train
    traincycle_eff = traincycle + random(0, rngmax + 1);

    // Train on signal
    digitalWrite(pin_train, HIGH);
    trainsigon = true;

    // Turn off first train flag (which ignores train cycle)
    if (firsttrain){
      firsttrain = false;
    }
    
    if (debugmode){
      Serial.print("Train ");
      Serial.print(trainremain);
      Serial.print(" starts at T = ");
      Serial.print(t1/1000);
      Serial.print(" with ");
      Serial.print(pulseremain);
      Serial.println(" pulses to start.");
    }
  }

  // Turn off train pulse
  if (trainsigon && ((t1 - t0train) >= trainsig_width)){
    digitalWrite(pin_train, LOW);
    trainsigon = false;
  }
}

void parsemenu(void){
  // Page down
  if ((button == 2) && !downbuttondown){
    if (cursorind < maxcursorind){
      cursorind++;
    }
    else{
      cursorind = 1;
    }
    downbuttondown = true;
  }
  if (button != 2){
    downbuttondown = false;
  }

  // Page up
  if ((button == 1) && !upbuttondown){
    if (cursorind > 1){
      cursorind--;
    }
    else{
      cursorind = maxcursorind;
    }
    upbuttondown = true;
  }
  if (button != 1){
    upbuttondown = false;
  }

  // Value up
  if ((button == 0) && !rightbuttondown){
    switch (cursorind){
      case 1:
        // pulse width
        pulsewidth = pulsewidth + pulsewidthinc;
        break;
      case 2:
        // pulse cycle
        pulsecycle = pulsecycle + pulsecycleinc;
        break;
      case 3:
        // pulse num
        if (pulsenum < 255){ // pulsenum is a byte, do not wrap to 0
          pulsenum = pulsenum + pulsenuminc;
        }
        break;
      case 4:
        // train cycle
        if (traincycle >= traincycleinc2){
          traincycle = traincycle + traincycleinc2;
        }
        else{
          traincycle = traincycle + traincycleinc1;
        }
        break;
      case 5:
        // train num
        if (!infinitymode){
          trainnum = trainnum + trainnuminc;
        }
        break;
      case 6:
        // train delay
        if (traindelay >= traindelayinc2){
          traindelay = traindelay + traindelayinc2;
        }
        else{
          traindelay = traindelay + traindelayinc1;
        }
        break;
      case 7:
        // RNG window
        rngmax = rngmax + rnginc;
        break;
    }
    rightbuttondown = true;
  }
  if (button != 0){
    rightbuttondown = false;
  }
  
  // Value down
  if ((button == 3) && !leftbuttondown){
    switch (cursorind){
      case 1:
        // pulse width
        if (pulsewidth > pulsewidthinc){
          pulsewidth = pulsewidth - pulsewidthinc;
        }
        break;
      case 2:
        // pulse cycle
        if (pulsecycle > pulsecycleinc){
          pulsecycle = pulsecycle - pulsecycleinc;
        }
        break;
      case 3:
        // pulse num
        if (pulsenum > pulsenuminc){
          pulsenum = pulsenum - pulsenuminc;
        }
        break;
      case 4:
        // train cycle
        if (traincycle > traincycleinc2){
          traincycle = traincycle - traincycleinc2;
        }
        else if(traincycle > traincycleinc1){
          traincycle = traincycle - traincycleinc1;
        }
        break;
      case 5:
        // train num
        if (trainnum > trainnuminc){
          if (!infinitymode){
            trainnum = trainnum - trainnuminc;  
          }
        }
        break;
      case 6:
        // train cycle
        if (traindelay > traindelayinc2){
          traindelay = traindelay - traindelayinc2;
        }
        else if(traindelay >= traindelayinc1){
          traindelay = traindelay - traindelayinc1;
        }
        break;
      case 7:
        // RNG window
        if (rngmax >= rnginc){
          rngmax = rngmax - rnginc;
        }
        break;
    }
    leftbuttondown = true;
  }
  if (button != 3){
    leftbuttondown = false;
  }
}

void drawmenu(void){
  // print the results to the lcd
  lcd.setCursor(0, 0);                   // set the LCD cursor   position

  switch (cursorind){
    case 1:
      lcd.print("Pulse width:    ");
      lcd.setCursor(0, 1);
      lcd.print(pulsewidth);
      lcd.print(" ms           ");
      break;
    case 2:
      lcd.print("Pulse cycle:    ");
      lcd.setCursor(0, 1);
      lcd.print(pulsecycle);
      lcd.print(" ms           ");
      break;
    case 3:
      lcd.print("Pulses per train:");
      lcd.setCursor(0, 1);
      lcd.print(pulsenum);
      lcd.print("               ");
      break;
    case 4:
      lcd.print("Train cycle:    ");
      lcd.setCursor(0, 1);
      lcd.print(traincycle/1000);
      lcd.print(" s           ");
      break;
    case 5:
      lcd.print("Num of trains:   ");
      lcd.setCursor(0, 1);
      if (infinitymode){
        lcd.print("INF");
      }
      else{
        lcd.print(trainnum);
      }
      lcd.print("              ");
      break;
    case 6:
      lcd.print("Train delay:    ");
      lcd.setCursor(0, 1);
      lcd.print(traindelay/1000);
      lcd.print(" s           ");
      break;
    case 7:
      lcd.print("RNG window:     ");
      lcd.setCursor(0, 1);
      lcd.print("+0 to +");
      lcd.print(rngmax/1000);
      lcd.print(" s       ");
      break;
    case maxcursorind:
      // Row 1: P<pulses>x<width>/<cycle> +<rng>
      // Row 2: T<trains>x<cycle> D<delay>
      lcd.print("P");
      lcd.print(pulsenum);
      lcd.print("x");
      lcd.print(pulsewidth);
      lcd.print("/");
      lcd.print(pulsecycle);
      lcd.print(" +");
      lcd.print(rngmax/1000);
      lcd.print("     ");
      lcd.setCursor(0, 1);
      lcd.print("T");
      if (!infinitymode){
        lcd.print(trainnum);
      }
      else{
        lcd.print("I");
      }
      lcd.print("x");
      lcd.print(traincycle/1000);
      lcd.print(" D");
      lcd.print(traindelay/1000);
      lcd.print("         ");
      break;
  }
}

void drawactive(void){
  // print the results to the lcd
  lcd.setCursor(0, 1);                   // set the LCD cursor   position
  if (delayon){
    lcd.print("Train delaying     ");
  }
  else if ((trainremain > 0) || (pulseremain > 0)){
    lcd.print("Train ON        ");
  }
  else{
    lcd.print("Train DONE       ");
  }


  // Serial
  lcd.setCursor(0, 0);                   // set the LCD cursor   position
  lcd.print("P");
  lcd.print(pulseremain);
  lcd.print(" ");
  lcd.print("T");
  if (infinitymode){
    lcd.print("I");
  }
  else{
    lcd.print(trainremain);
  }
  lcd.print(" ");
  if (delayon){
    lcd.print("D");
    lcd.print(tnowdelay/1000);
    lcd.print("/");
    lcd.print(traindelay_eff/1000);
    lcd.print("     ");
  }
  else{
    lcd.print("R");
    lcd.print(tnowtrain/1000);
    lcd.print("/");
    lcd.print(traincycle_eff/1000);
    lcd.print("    ");
  }
}

void parsehold(void){
  // Holding start
  if (button == 4){
    startbuttoncurrenttime = millis();
    // First time start button down
    if (!startbuttondown){
      startbuttondowntime = startbuttoncurrenttime;
      startbuttondown = true;
      holdhandled = false;
    }
    else if (!holdhandled && (startbuttoncurrenttime - startbuttondowntime > startbuttonhold)){
      // Gets here if holding long enough
      holdhandled = true; // One action per hold: release select before the next one
      if (!trainon && !delayon){
        // Starting delay, which can be 0
        // Seed from a floating analog pin so every run differs
        seedrng();
        traindelay_eff = traindelay + random(0, rngmax + 1);
        traincycle_eff = traincycle;
        delayon = true;
        t0delay = t1;
        tnowdelay = 0;
  
        if (debugmode){
          Serial.print("Train delay starting at (s): ");
          Serial.println(t1/1000);
          Serial.print("Train delay with RNG (ms): ");
          Serial.println(traindelay_eff);
        }
      }
      else{
        // Reset (also aborts a running train or delay)
        delayon = false;
        trainon = false;
        pulseon = false;
        traindone = false;
        firsttrain = false;
        trainsigon = false;
        pulseremain = 0;
        trainremain = 0;
        digitalWrite(13, LOW);
        digitalWrite(pin, LOW);
        digitalWrite(pin_train, LOW);
        if (debugmode){
          Serial.print("Train reset at (s): ");
          Serial.println(t1/1000);
        }
      }
    }
  }
  else{
    startbuttondown = false;
  }
}

void drawhold(void){
  // Pushing
  if (startbuttondown){
    lcd.setCursor(15, 1);
    lcd.print("H");
  }
  else{
    lcd.setCursor(15, 1);
    lcd.print(" ");
  }
}
