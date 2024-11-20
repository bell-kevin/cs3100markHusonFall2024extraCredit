// file: messages.h
// definition of the message types for mmio communication
// and constants and type definitions
//

#define MMIOFAN "/tmp/mmio_fan.bin"
#define MMIOTEMP "/tmp/mmio_temp.bin"
#define MMIOSIZE 4096
#define MSGSIZE 8
#define SEM_TEMP_RDY "/sem-temp-ready"  // semaphore temperature sensor
#define SEM_FAN_RDY "/sem-fan-ready"	// semaphore fan control
#define FANCMD "/sem-fan-command"		// signal device command ready
#define TEMPCMD "/sem-temp-command"		// signal devide command ready
#define FANATTN "/sem-fanattn"
#define TEMPATTN "/sem-tempattn"

typedef union Msg {
	float f;
	int i;
} Msg;
	
typedef Msg Buf[2];

// These are the command codes for each device (high order byte of register)
#define NO_CMD   0x00		// used to indicate the register has no command

#define FAN_INIT 0x80		// initialize fan to CHNG 1, speed 0
#define FAN_STAT 0x40		// report fan status, speed in % and RPM
#define FAN_SPEC 0x20		// report fan specification, current CHNG, max RPM
#define FAN_INCR 0x10		// increment fan speed by CHNG RPM
#define FAN_SETR 0x08		// set fan speed to RPM field (max if too big)
#define FAN_DECR 0x04		// decrement fan speed by CHNG RPM
#define FAN_CHNG 0x02		// set RPM change amount to RPM field 
#define FAN_OFF  0x01		// set fan RPM to zero

#define TEMP_INIT 0x80		// initialize temperature sensor to report temp
#define TEMP_UPDT 0x01		// Update current temperature upon receipt of cmd
#define TEMP_FREQ 0x04		// Set update frequency in milliseconds

