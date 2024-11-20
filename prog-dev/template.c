// filename:  thermal.c
/* This program is a template file for the user side of the low-level I/O 
 * programming assignment.  There is a minimal menu funtion and a function
 * to display a static temperature and RPM message by overwriting the 
 * same line.
 */ 

#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <fcntl.h>		
#include <sys/stat.h>	
#include <sys/mman.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <semaphore.h>
#include "messages.h"
#include <stdbool.h>

// Global variables that must be outside the main program
sem_t *fan_ready, *temp_ready;  // these are the semaphores for control
sem_t *fancmd, *tempcmd;  // semaphores used to signal a command is sent	
sem_t *fanattn, *tempattn;		// attention signal for issuing commands

// function prototypes for string management and the user menu
int dispmenu(void);					// display and return choice
int kbhit(void);
int fanmenu(void);
int tempmenu(void);

// Main program displays a menu for user operation.
int main() {
	typedef union floatint {
		float f;
		int i;
	} floatint;
	Buf *fanbuf;			// fan buffer
    Buf *tempbuf;			// temperature message
    int fan_rdy_val, temp_rdy_val;
	int menuchoice = 0;
    //char *line = NULL;		// NULL allocates memory
    //size_t len=0;			// getline length, and receive buffer length
	int fdf, fdt;			// file descriptors for the mmio files
	struct stat file_info;  // used to check the size of the file
	off_t file_size;
	int fanrpm = 0, semval, fanchng, tempfreq;
	int fanperc = 0, semreadval, semfattn, semtattn;
	floatint tbuf;			// used for conversion of temperature
	float temp = 20.0;
	int tcmd, fcmd;			// used to get the semaphore value
	bool redisplay = false;	// used to control whether new RPM and temp displayed
	char line[128];			// input line for numeric values with fgets
	char c; 				// used to clear input buffer
	
	// first we need to set up the semaphores, the two processes share 
	// the same semaphores because of the name.  Both initialized to zero.
	// sem_open is used to create a semaphore or link to an existing one
	if ((temp_ready = sem_open(SEM_TEMP_RDY, O_CREAT, 0666, 0)) == SEM_FAILED) {
		perror("Error opening temp_ready semaphore\n");
		exit(1);
	}
	if ((fan_ready = sem_open(SEM_FAN_RDY, O_CREAT, 0666, 0)) == SEM_FAILED) {
		perror("Error opening fan_ready semaphore\n");
		exit(1);
	}
	if ((tempcmd = sem_open(TEMPCMD, O_CREAT, 0666, 0)) == SEM_FAILED) {
		perror("Error opening tempcmd semaphore\n");
		exit(1);
	}
	if ((fancmd = sem_open(FANCMD, O_CREAT, 0666, 0)) == SEM_FAILED) {
		perror("Error opening fancmd semaphore\n");
		exit(1);
	}
	if ((fanattn = sem_open(FANATTN, O_CREAT, 0666, 0)) == SEM_FAILED) {
		perror("Error opening fancmd semaphore\n");
		exit(1);
	}
	if ((tempattn = sem_open(TEMPATTN, O_CREAT, 0666, 0)) == SEM_FAILED) {
		perror("Error opening fancmd semaphore\n");
		exit(1);
	}
	// user.c raises the cmd and attn semaphores, while the devices (post)
	// the ready semaphores.  These are used to clear all communication before
	// a command is issued and responded to.

	// Now set up the two files for mmio, first the data one to write to
    if ((fdf = open(MMIOFAN, O_RDWR | O_CREAT | O_TRUNC, (mode_t)0666)) == -1) {
        perror("File openning failed.");
        return EXIT_FAILURE;
    }
    // gather file status information to check the size of the file
    if (fstat(fdf, &file_info) == -1) {
        close(fdf);
        perror("fstat failed.");
        return EXIT_FAILURE;
    }    
	// get the size of the file
	file_size = file_info.st_size;
    if (file_size < MMIOSIZE) // file will hold one data message
		if (ftruncate(fdf, MMIOSIZE) == -1) {
			close(fdf);
			perror("ftruncate failed.");
			return EXIT_FAILURE;
		};    
	
	// Now do the same for the temperature
	if ((fdt = open(MMIOTEMP, O_RDWR | O_CREAT | O_TRUNC, (mode_t)0666)) == -1) {
        perror("File openning failed.");
        return EXIT_FAILURE;
    }
    
    // gather file status information to check the size of the file
    if (fstat(fdt, &file_info) == -1) {
        close(fdt);
        perror("fstat failed.");
        return EXIT_FAILURE;
    }    
	// get the size of the file
	file_size = file_info.st_size;

    // Set the file size using ftruncate, it should be the size allocated
    // space. Writing to a file region via MMIO which does not actually
    // exist will generate a sigbus fault. (one message size would be okay).
    if (file_size < MMIOSIZE) // file will hold one data message
		if (ftruncate(fdt, MMIOSIZE) == -1) {
			close(fdt);
			perror("ftruncate failed.");
			return EXIT_FAILURE;
		};

    // Map the file into memory
    fanbuf = (Buf*)mmap(NULL, MSGSIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fdf, 0);
    if (fanbuf == MAP_FAILED) {
        close(fdf);
        perror("mmap");
        return -1;
    }
	fanbuf[0]->i = fanbuf[0]->i ^ fanbuf[0]->i;
    // Map the files into memory
    tempbuf = (Buf*)mmap(NULL, MSGSIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fdt, 0);
    if (tempbuf == MAP_FAILED) {
        close(fdt);
        perror("mmap");
        return -1;
    }
    tempbuf[0]->i = tempbuf[0]->i ^ tempbuf[0]->i;

//  Now initialize each device
	// build value for fan buffer
	// put value into fanbuf
	// post fancmd

	semval = 0; 
	sem_getvalue(fancmd, &semval);
	fanbuf[0]->i = fanbuf[0]->i ^ fanbuf[0]->i;	// clear the buffer
	fanbuf[0]->i = FAN_INIT << 24;
	sem_post(fancmd);	
	
	// build value for temp buffer
	// put value into tempbuf
	// post tempcmd
	semval = 0; ; 
	sem_getvalue(tempcmd, &semval);
	tempbuf[0]->i = tempbuf[0]->i ^ tempbuf[0]->i; // clear the buffer 
	tempbuf[0]->i = TEMP_INIT  << 24;
	sem_post(tempcmd);
 
	printf("Wait for device initialization\n");
	do {
		sleep(1);
		sem_getvalue(fancmd, &fcmd);
		sem_getvalue(tempcmd, &tcmd);
	} while (fcmd !=0 || tcmd != 0);
	printf("Devices report initialization\n");
	
/* This is the main loop of the program, loop until the user exits. 
 * 
 * We are using both the command semaphores and the ready semaphores as
 * signals.  fancmd and tempcmd indicate a command from the user program 
 * is waiting to be processed, while fan_ready and temp_ready indicate 
 * data from the device.  
 * 
 * NOTE: if the command semaphore is 1, the device hasn't processed the laast
 * command yet.
 * 
 */
	
    do {  // loop until user exits
		sleep(0.5);
		if (!kbhit()) {		// user has not pressed key, display 
			//  get the fan speed if there is a new one
			//redisplay = false;
			sem_getvalue(fan_ready, &semval);
			if (semval) {		// new fan value
				fanrpm = fanbuf[1]->i & 0x1FFF;
				fanperc = (fanbuf[1]->i >> 16) & 0x07F;
				sem_wait(fan_ready);	// clear semaphore
				redisplay = true;
			}
			sem_getvalue(temp_ready, &semval);
			// get the temperature if there is a new one
			if (semval) {		// new temp value
				tbuf.i = (tempbuf[1]->i << 8);	// we can only shift integers
				temp = tbuf.f;					// we need the float
				sem_wait(temp_ready);			// clear semaphore
				//redisplay = true;
			}
			
			// display the current values of fan speed and  temperature
			//if (redisplay) {
				printf("\r                                                      ");
				printf("\r\tFan: %'d RPM\t %d\% \tTemp: %5.2f            ", 
						fanrpm, fanperc, temp);
			//}
		} else {  // user pressed a key, issue the appropriate command
			// you will need to add a submenu to choose the fan or temperature
			// command to send to the device
			printf("\r                                                      \n");
			menuchoice = dispmenu();

			switch (menuchoice) {
				case 1: 
					// Check if the semaphore fanattn, if it is zero, then
					//     sem_post fanattn to indicate you are sending a 
					//     command, then build the command and sem_post fancmd
					//   
					// Fan operations: Get status, increase speed by CHNG, 
					// decrease speed by CHNG, set fan speed, set CHNG RPM,
					//  turn the fan off (speed to zero)
					// You MUST "sem_post(fancmd)" for any commands
					// My basic method:
					//		get the value of the fanattn semaphore
					//		if semfattan is not set
					//			sem_post fanattn
					//			display menu and get desired fan operation
					//			For which ever command
					//				get the value off fancmd until it is zero
					//				fill the command buffer (fanbuf[0]->i)
					//					you may need to read in values for this
					//					I suggest fgets, as stdin is funky with
					// 					the kbhit function
					//			sem_post fancmd
					//			only for menu options with a response  (STAT and SPEC)
					//				sem_wait for fan_ready
					//				read and print the command response
					//		at the end of fan options, 
					//		get the value of fancmd, while it is one sem_getvalue again
					//		sem_wait(fanattn)
					sem_getvalue(fanattn, &semfattn);
					if (!semfattn) {
						sem_post(fanattn);
						switch (fanmenu()) {
							case FAN_STAT:
							
							
							
								break;
							case FAN_SPEC:
							
							
							
								break;
							case FAN_INCR:
							
							
							
								break;
							case FAN_SETR:
							
							
							
								break;
							case FAN_DECR: 
							
							
							
								break;
							case FAN_CHNG:
							
							
							
								break;
							case FAN_OFF:
							
							
							
						}
					}
					
					
					break;
				case 2: 
					// See my basic method description above for how to 
					// create each message to send  
					// Don't forget to clear tempattn at the end.
					// Temperature sensor operations: set update frequency,
					// get current temperature, you MUST "sem_post(tempcmd)"
					sem_getvalue(tempattn, &semtattn);
					if (!semtattn) {
						sem_post(tempattn);
						switch (tempmenu()) {
							case TEMP_UPDT:
							
							
							
								break;
							case TEMP_FREQ:
							
							
							
						}
					} 
					
					
					break;
				case 3: // exit the program, nothing to do
					break;
				default:
					printf("Errorneous value returned from menu\n");
				}
			}
	} while (menuchoice != 3);
	printf("Exiting program now\n");

    // Unmap the memory
    if (munmap(fanbuf, MSGSIZE) == -1) {
        perror("munmap");
    }
    if (munmap(tempbuf, MSGSIZE) == -1) {
        perror("munmap");
    }
 
	// clean up file and semaphores
	close(fdf);
	close(fdt);
	sem_close(temp_ready);
	sem_close(fan_ready);
	sem_close(tempcmd);
	sem_close(fancmd);
	sem_close(fanattn);
	sem_close(tempattn);
	sem_unlink(SEM_FAN_RDY);
	sem_unlink(SEM_TEMP_RDY);
	sem_unlink(FANCMD);
	sem_unlink(TEMPCMD);
	sem_unlink(TEMPATTN);
	sem_unlink(FANATTN);

    return 0;
} // end of main program



// This displays the menu and returns the menu choice
// NOTE: This is NOT robust.. I was in a hurry
int dispmenu(void) {
	int choice = -1;
	char c;
    char line[128];  // *line = NULL;		// NULL allocates memory
    //size_t len=0;	// getline length, and receive buffer length
	
	// clear the input buffer
	c = getchar();
	while(choice < 1 || choice > 3) {
		printf("\n\nPlease choose from the following options.\n\n");
		printf("\t1 - Perform fan operations\n");
		printf("\t2 - Perform temperature sensor operations\n");
		printf("\t3 - Exit the program\n\n");
		printf("\t\tChoice? ");
		fgets(line, 127, stdin); //  getline(&line, &len, stdin);
		sscanf(line, "%d", &choice);
	}
	//free(line);
	return choice;
}

int kbhit(void)
{
	struct termios oldt, newt;	// structures from termios.h
	int ch;						// character from stdin
	int oldf;					// variable for stdin status flags
 
	tcgetattr(STDIN_FILENO, &oldt);		// get terminal stdin attributes
	newt = oldt;						// copy attributes to newt
	newt.c_lflag &= ~(ICANON | ECHO);	// set attr to non-canonical, no echo
	tcsetattr(STDIN_FILENO, TCSANOW, &newt); // change immediate to new setting
	oldf = fcntl(STDIN_FILENO, F_GETFL, 0);	// get status flags for stdin
	fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK); // stdin to non-blocking
 
	ch = getchar();	// get a character from stdin
 
	tcsetattr(STDIN_FILENO, TCSANOW, &oldt);	// reset stdin attributes
	fcntl(STDIN_FILENO, F_SETFL, oldf);			// reset status flags
 
	if(ch != EOF)			// if a key has been pressed
	{
		ungetc(ch, stdin);	// put the char back into the buffer
		return 1;			// return 1
	}
 
	return 0;				// if no key pressed return 0
}


int fanmenu(void) {
	int choice = -1;
	char c;
    char line[128];  
	int retarray[] = {FAN_STAT, FAN_SPEC, FAN_INCR, FAN_SETR, 
					FAN_DECR, FAN_CHNG, FAN_OFF};
	while(choice < 1 || choice > 7) {
		printf("\n\nFan Device Options:\n");
		printf("\t1 - Display current fan status\n");
		printf("\t2 - Display fan specifications\n");
		printf("\t3 - Increment fan speed by CHNG value\n");
		printf("\t4 - Set absolute fan speed\n");
		printf("\t5 - Decrement fan speed by CHNG value\n");
		printf("\t6 - Change increment and decrement value\n");
		printf("\t7 - Turn fan off\n");
		printf("\n\n\tEnter Menu Choice:");
		fgets(line, 127, stdin); //  getline(&line, &len, stdin);
		sscanf(line, "%d", &choice);
	}
	return retarray[choice-1];
}
		
int tempmenu(void) {
	int choice = -1;
	char c;
    char line[128];  
	int retarray[] = {TEMP_UPDT, TEMP_FREQ};
	while(choice < 1 || choice > 2) {
		printf("\n\tTemperature Sensor Device Options:\n");
		printf("\t1 - Perform immediate temperature update\n");
		printf("\t2 - Set frequency of temperature reporting\n");
		printf("\n\n\tEnter Menu Choice:");
		fgets(line, 127, stdin); //  getline(&line, &len, stdin);
		sscanf(line, "%d", &choice);
	}
	return retarray[choice-1];
}
		

