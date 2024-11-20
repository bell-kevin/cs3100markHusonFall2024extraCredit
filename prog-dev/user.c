// Kevin Bell
// Dr. Mark Huson
// CS 3100 - Operating Systems
// Fall 2024
// Extra credit assignment
// filename: user.c
/* This program is a user-side implementation for interacting with simulated fan and temperature
 * sensor devices using memory-mapped I/O and semaphores. It initializes the devices, periodically
 * reads data from the temperature sensor, adjusts the fan speed to maintain a temperature range,
 * and provides a menu for manual user operations. Compile this program with: make user.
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
sem_t *fan_ready, *temp_ready;  // Semaphores for device data readiness
sem_t *fancmd, *tempcmd;        // Semaphores to signal command availability
sem_t *fanattn, *tempattn;      // Attention semaphores for issuing commands

// Function prototypes for string management and the user menu
int dispmenu(void);   // Display and return choice
int kbhit(void);
int fanmenu(void);
int tempmenu(void);

// Main program
int main() {
    typedef union floatint {
        float f;
        int i;
    } floatint;
    Buf *fanbuf;        // Fan buffer
    Buf *tempbuf;       // Temperature buffer
    int fan_rdy_val, temp_rdy_val;
    int menuchoice = 0;
    int fdf, fdt;       // File descriptors for the MMIO files
    struct stat file_info;  // Used to check the size of the file
    off_t file_size;
    int fanrpm = 0, semval, semreadval, semfattn, semtattn;
    int fanperc = 0, semcmdval;
    floatint tbuf;      // Used for conversion of temperature
    float temp = 20.0;
    int tcmd, fcmd;     // Used to get the semaphore value
    bool redisplay = false; // Control whether new RPM and temp displayed
    char line[128];     // Input line for numeric values with fgets
    int fan_max_rpm = 0, chng_value = 1;
    int desired_rpm;
    float desired_fan_percentage;
    int semtempattn;
    int tempfreq = 1000; // Temperature update frequency in milliseconds

    int semfanattn;

    // Initialize semaphores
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
        perror("Error opening fanattn semaphore\n");
        exit(1);
    }
    if ((tempattn = sem_open(TEMPATTN, O_CREAT, 0666, 0)) == SEM_FAILED) {
        perror("Error opening tempattn semaphore\n");
        exit(1);
    }

    // Set up the MMIO files for the fan
    if ((fdf = open(MMIOFAN, O_RDWR | O_CREAT | O_TRUNC, (mode_t)0666)) == -1) {
        perror("File opening failed.");
        return EXIT_FAILURE;
    }
    if (fstat(fdf, &file_info) == -1) {
        close(fdf);
        perror("fstat failed.");
        return EXIT_FAILURE;
    }
    file_size = file_info.st_size;
    if (file_size < MMIOSIZE)
        if (ftruncate(fdf, MMIOSIZE) == -1) {
            close(fdf);
            perror("ftruncate failed.");
            return EXIT_FAILURE;
        }

    // Set up the MMIO files for the temperature sensor
    if ((fdt = open(MMIOTEMP, O_RDWR | O_CREAT | O_TRUNC, (mode_t)0666)) == -1) {
        perror("File opening failed.");
        return EXIT_FAILURE;
    }
    if (fstat(fdt, &file_info) == -1) {
        close(fdt);
        perror("fstat failed.");
        return EXIT_FAILURE;
    }
    file_size = file_info.st_size;
    if (file_size < MMIOSIZE)
        if (ftruncate(fdt, MMIOSIZE) == -1) {
            close(fdt);
            perror("ftruncate failed.");
            return EXIT_FAILURE;
        }

    // Map the files into memory
    fanbuf = (Buf*)mmap(NULL, MSGSIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fdf, 0);
    if (fanbuf == MAP_FAILED) {
        close(fdf);
        perror("mmap");
        return -1;
    }
    fanbuf[0]->i = 0;

    tempbuf = (Buf*)mmap(NULL, MSGSIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fdt, 0);
    if (tempbuf == MAP_FAILED) {
        close(fdt);
        perror("mmap");
        return -1;
    }
    tempbuf[0]->i = 0;

    // Initialize devices
    fanbuf[0]->i = FAN_INIT << 24;
    sem_post(fancmd);

    tempbuf[0]->i = TEMP_INIT << 24;
    sem_post(tempcmd);

    printf("Wait for device initialization\n");
    do {
        sleep(1);
        sem_getvalue(fancmd, &fcmd);
        sem_getvalue(tempcmd, &tcmd);
    } while (fcmd != 0 || tcmd != 0);
    printf("Devices report initialization\n");

    // Get fan specifications (maximum RPM and CHNG value)
    sem_getvalue(fanattn, &semfattn);
    if (!semfattn) {
        sem_post(fanattn);
        fanbuf[0]->i = FAN_SPEC << 24;
        sem_post(fancmd);
        // Wait for command to be processed
        while (1) {
            sem_getvalue(fancmd, &fcmd);
            if (fcmd == 0)
                break;
            usleep(100000); // sleep 0.1 second
        }
        // Wait for fan_ready
        sem_wait(fan_ready);
        // Read and print response
        int response = fanbuf[1]->i;
        chng_value = (response >> 16) & 0xFFFF;
        fan_max_rpm = response & 0xFFFF;
        printf("Fan specifications: CHNG value = %d, Max RPM = %d\n", chng_value, fan_max_rpm);
        // Clear fanattn
        sem_wait(fanattn);
    }

    // Main loop
    do {
        sleep(1);
        if (!kbhit()) {  // User has not pressed key
            // Get fan status if new data is available
            sem_getvalue(fan_ready, &semval);
            if (semval) {  // New fan value
                fanrpm = fanbuf[1]->i & 0x1FFF;
                fanperc = (fanbuf[1]->i >> 16) & 0x7F;
                sem_wait(fan_ready);    // Clear semaphore
                redisplay = true;
            }
            // Get temperature if new data is available
            sem_getvalue(temp_ready, &semval);
            if (semval) {  // New temp value
                tbuf.i = tempbuf[1]->i << 8;
                temp = tbuf.f;
                sem_wait(temp_ready);   // Clear semaphore
            }
            // Adjust fan speed based on temperature
            desired_fan_percentage = 0.0;
            if (temp >= 20.0) {
                desired_fan_percentage = (temp - 20.0) * 10.0;
                if (desired_fan_percentage > 100.0)
                    desired_fan_percentage = 100.0;
                if (desired_fan_percentage < 0.0)
                    desired_fan_percentage = 0.0;
            }
            if ((int)desired_fan_percentage != fanperc) {
                desired_rpm = (int)(desired_fan_percentage / 100.0 * fan_max_rpm + 0.5);
                sem_getvalue(fanattn, &semfattn);
                if (!semfattn) {
                    sem_post(fanattn);
                    fanbuf[0]->i = FAN_SETR << 24;
                    int rpm_field = desired_rpm & 0x1FFF; // R field is 13 bits
                    fanbuf[0]->i |= rpm_field;
                    sem_post(fancmd);
                    while (1) {
                        sem_getvalue(fancmd, &fcmd);
                        if (fcmd == 0)
                            break;
                        usleep(100000); // sleep 0.1 second
                    }
                    sem_wait(fanattn);
                }
            }
            // Display current values
            printf("\r                                                      ");
            printf("\r\tFan: %'d RPM\t %d%% \tTemp: %5.2f°C            ", fanrpm, fanperc, temp);
            fflush(stdout);
        } else {  // User pressed a key
            getchar();      // Consume the key press
            printf("\r                                                      \n");
            menuchoice = dispmenu();
            switch (menuchoice) {
                case 1:
                    // Fan operations
                    sem_getvalue(fanattn, &semfanattn);
                    if (!semfanattn) {
                        sem_post(fanattn);
                        int fan_cmd_choice = fanmenu();
                        // Build command
                        fanbuf[0]->i = fan_cmd_choice << 24;
                        if (fan_cmd_choice == FAN_SETR) {
                            // Prompt user for RPM value
                            int rpm_value = 0;
                            printf("Enter desired RPM (max %d): ", fan_max_rpm);
                            fgets(line, 127, stdin);
                            sscanf(line, "%d", &rpm_value);
                            if (rpm_value > fan_max_rpm)
                                rpm_value = fan_max_rpm;
                            if (rpm_value < 0)
                                rpm_value = 0;
                            // Set RPM field
                            int rpm_field = rpm_value & 0x1FFF; // R field is 13 bits
                            fanbuf[0]->i |= rpm_field;
                        } else if (fan_cmd_choice == FAN_CHNG) {
                            // Prompt user for CHNG value
                            int chng_value_input = 0;
                            printf("Enter CHNG value (positive integer): ");
                            fgets(line, 127, stdin);
                            sscanf(line, "%d", &chng_value_input);
                            if (chng_value_input < 0)
                                chng_value_input = 0;
                            // Set RPM field to CHNG value
                            int rpm_field = chng_value_input & 0x1FFF; // R field is 13 bits
                            fanbuf[0]->i |= rpm_field;
                        }
                        // Post fancmd
                        sem_post(fancmd);
                        // Wait for command to be processed
                        while (1) {
                            sem_getvalue(fancmd, &fcmd);
                            if (fcmd == 0)
                                break;
                            usleep(100000); // sleep 0.1 second
                        }
                        // For commands that have responses
                        if (fan_cmd_choice == FAN_STAT || fan_cmd_choice == FAN_SPEC) {
                            // Wait for fan_ready
                            sem_wait(fan_ready);
                            // Read and print response
                            int response = fanbuf[1]->i;
                            int resp_chng = (response >> 16) & 0xFFFF;
                            int resp_value = response & 0xFFFF;
                            if (fan_cmd_choice == FAN_STAT) {
                                printf("Fan Status:\n");
                                printf("CHNG value: %d\n", resp_chng);
                                printf("Current RPM: %d\n", resp_value);
                            } else if (fan_cmd_choice == FAN_SPEC) {
                                printf("Fan Specifications:\n");
                                printf("CHNG value: %d\n", resp_chng);
                                printf("Maximum RPM: %d\n", resp_value);
                            }
                        }
                        // Clear fanattn
                        sem_wait(fanattn);
                    }
                    break;
                case 2:
                    // Temperature sensor operations
                    sem_getvalue(tempattn, &semtempattn);
                    if (!semtempattn) {
                        sem_post(tempattn);
                        int temp_cmd_choice = tempmenu();
                        // Build command
                        tempbuf[0]->i = temp_cmd_choice << 24;
                        if (temp_cmd_choice == TEMP_FREQ) {
                            // Prompt user for frequency value
                            int freq_value = 0;
                            printf("Enter update frequency in milliseconds (max 10000 ms): ");
                            fgets(line, 127, stdin);
                            sscanf(line, "%d", &freq_value);
                            if (freq_value > 10000)
                                freq_value = 10000;
                            if (freq_value < 1)
                                freq_value = 1;
                            // Set T field to frequency value
                            tempbuf[0]->i |= freq_value & 0xFFFFFF; // T field is 24 bits
                        }
                        // Post tempcmd
                        sem_post(tempcmd);
                        // Wait for command to be processed
                        while (1) {
                            sem_getvalue(tempcmd, &tcmd);
                            if (tcmd == 0)
                                break;
                            usleep(100000); // sleep 0.1 second
                        }
                        // For TEMP_UPDT, wait for temp_ready
                        if (temp_cmd_choice == TEMP_UPDT) {
                            // Wait for temp_ready
                            sem_wait(temp_ready);
                            // Read temperature
                            tbuf.i = tempbuf[1]->i << 8;
                            temp = tbuf.f;
                            printf("Current Temperature: %.2f°C\n", temp);
                        }
                        // Clear tempattn
                        sem_wait(tempattn);
                    }
                    break;
                case 3:
                    // Exit the program
                    break;
                default:
                    printf("Erroneous value returned from menu\n");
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

    // Clean up files and semaphores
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

// Displays the main menu and returns the user's choice
int dispmenu(void) {
    int choice = -1;
    char line[128];

    while (choice < 1 || choice > 3) {
        printf("\n\nPlease choose from the following options.\n\n");
        printf("\t1 - Perform fan operations\n");
        printf("\t2 - Perform temperature sensor operations\n");
        printf("\t3 - Exit the program\n\n");
        printf("\t\tChoice? ");
        fgets(line, 127, stdin);
        sscanf(line, "%d", &choice);
    }
    return choice;
}

// Checks if a key has been pressed
int kbhit(void) {
    struct termios oldt, newt;  // Structures from termios.h
    int ch;
    int oldf;

    tcgetattr(STDIN_FILENO, &oldt);            // Get terminal attributes
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);          // Disable canonical mode and echo
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);   // Set new terminal attributes
    oldf = fcntl(STDIN_FILENO, F_GETFL, 0);    // Get current file status flags
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);  // Set non-blocking read

    ch = getchar();    // Attempt to read a character

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);   // Restore old terminal attributes
    fcntl(STDIN_FILENO, F_SETFL, oldf);        // Restore old file status flags

    if (ch != EOF) {
        ungetc(ch, stdin);  // Put the character back into the buffer
        return 1;
    }

    return 0;
}

// Displays the fan operations menu and returns the chosen command code
int fanmenu(void) {
    int choice = -1;
    char line[128];
    int retarray[] = {FAN_STAT, FAN_SPEC, FAN_INCR, FAN_SETR,
                      FAN_DECR, FAN_CHNG, FAN_OFF};

    while (choice < 1 || choice > 7) {
        printf("\n\nFan Device Options:\n");
        printf("\t1 - Display current fan status\n");
        printf("\t2 - Display fan specifications\n");
        printf("\t3 - Increment fan speed by CHNG value\n");
        printf("\t4 - Set absolute fan speed\n");
        printf("\t5 - Decrement fan speed by CHNG value\n");
        printf("\t6 - Change increment and decrement value\n");
        printf("\t7 - Turn fan off\n");
        printf("\n\n\tEnter Menu Choice: ");
        fgets(line, 127, stdin);
        sscanf(line, "%d", &choice);
    }
    return retarray[choice - 1];
}

// Displays the temperature sensor operations menu and returns the chosen command code
int tempmenu(void) {
    int choice = -1;
    char line[128];
    int retarray[] = {TEMP_UPDT, TEMP_FREQ};

    while (choice < 1 || choice > 2) {
        printf("\n\tTemperature Sensor Device Options:\n");
        printf("\t1 - Perform immediate temperature update\n");
        printf("\t2 - Set frequency of temperature reporting\n");
        printf("\n\n\tEnter Menu Choice: ");
        fgets(line, 127, stdin);
        sscanf(line, "%d", &choice);
    }
    return retarray[choice - 1];
}



