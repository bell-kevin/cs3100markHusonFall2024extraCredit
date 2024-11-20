<a name="readme-top"></a>

# Program - Binary I/O to pseudo-devices

This is a Linux assignment, not Xv6
Purpose:

To demonstrate formatted binary communications similar to what would be used for communicating with a system device, and to provide experience with low level communications protocols and libraries.
Discussion:

Communications with devices occurs using protocols based on the requirements of the device and on the communications method used.  All devices in a computer system require a method of communication (usually a bus, DMA, or memory mapped communication) and a language to communicate with.  This language is the major focus of this assignment, as we will be using memory mapped i/o (MMIO) as the underlying communication method.

We will be modeling communication with a temperature sensor and fan in this program.  Each device uses one or more registers for receiving commands and sending data.  Register sizes in these cases depend on the device being used.  Since we don't have actual devices on our Linux Virtual Machines we will be simulating the behavior of these two devices.  The protocol description for these devices is in Communications protocol for devices.

Your program will be required to perform the following actions:

        Initialize the state of each device via command
        Periodically read the data provided by the temperature sensor
        Adjust the speed of the fan to maintain a temperature range reported by the temperature sensor

The general structure of your program should perform the following functions:

    Initialize the MMIO communications and initialize the devices
    Inside a loop
        Display the temperature and fan speed in RPM every second
        If the temperature increases by 

, you should increase fan speed by  approximately 10%.  At

        the fan  should be at 100% of the maximum speed
        Upon user input, display a menu allowing the user to manually read the temperature or set the fan speed to a percentage value, or exit the program

Use the provided "kbhit()" function to recognize user input.  For your program output, you should display the menu before the loop starts, then redisplay the menu and accept user input only if the user presses a key on the keyboard.  You may decide if you want to key the key used to display the menu or if you want to dispose of it and accept the input only after displaying the menu.
Resources:

You may/should use all of the following resources for this programming assignment:

    Your homework on low-level communications using MMIO
    This provided zip file 

    Download This provided zip file containing the header files, a program template with the kbhit() function include, and either object file(s) that can be linked separately into  executables or the executables themselves, that will be used to simulate the temperature sensor and fan devices.

You may also use any other resources you find on the Internet, but you should document what you have used in the comments of your code.  NOTE: this is likely to be an unhelpful waste of your time in solving this assignment.

Example documentation for the types of devices we are using can be found at:

    ACPI specification on Thermal Control for OSs 

Links to an external site.
Texas Instruments product sheet for SMBus TMP275 sensor
Links to an external site.
Cypress Perform Fan Controller 2.20, 16 PWM controller

    Links to an external site.

Pointers and hints:

Bit manipulation will be necessary for this assignment.  This will be similar to what you did in your CS 2810 course.  You will need to mask bits to select values in the data received from the devices and prepare commands for the devices by setting bit values in the commands you send.

Typing a hexadecimal value in C only requires that "0x" be prepended to the value.  For example the decimal value 16, can be obtained by typing "0x10".

You will need to set the appropriate bits in any commands sent to the devices and decode the returned values from the devices for display. The appropriate way to set bit values and retrieve bit values will involve binary operations in C.  In particular, bit-wise and and or ('&' and '|' respectively) and shift operations are all you need to solve this program.
Video demonstration of the program
Links to an external site.
Turn-in requirements:

Make no modifications to the header file.  Submit only your user.c program file.

--------------------------------------------------------------------------------------------------------------------------
== We're Using GitHub Under Protest ==

This project is currently hosted on GitHub.  This is not ideal; GitHub is a
proprietary, trade-secret system that is not Free and Open Souce Software
(FOSS).  We are deeply concerned about using a proprietary system like GitHub
to develop our FOSS project. I have a [website](https://bellKevin.me) where the
project contributors are actively discussing how we can move away from GitHub
in the long term.  We urge you to read about the [Give up GitHub](https://GiveUpGitHub.org) campaign 
from [the Software Freedom Conservancy](https://sfconservancy.org) to understand some of the reasons why GitHub is not 
a good place to host FOSS projects.

If you are a contributor who personally has already quit using GitHub, please
email me at **bellKevin@pm.me** for how to send us contributions without
using GitHub directly.

Any use of this project's code by GitHub Copilot, past or present, is done
without our permission.  We do not consent to GitHub's use of this project's
code in Copilot.

![Logo of the GiveUpGitHub campaign](https://sfconservancy.org/img/GiveUpGitHub.png)

<p align="right">(<a href="#readme-top">back to top</a>)</p>
