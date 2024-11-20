# Makefile for the simulated devices program
#
# NOTE: need to link with -lrt for the mmio and semaphore code
#
all: user  devices

user: user.c messages.h
	gcc -o user user.c -lrt

devices: devices.c messages.h
	gcc -o devices devices.c -lrt


clean:
	rm devices user
