PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
CFLAGS += -Wall -Os
all: temps-bundle.elf
main.o: main.c kstuff-temps.elf ps5-backpork.elf OnionHEN.elf
temps-bundle.elf: main.o
	$(CC) -o $@ main.o
clean:
	rm -f *.o temps-bundle.elf
