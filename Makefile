CC     = gcc
CFLAGS = -Wall -Wextra -O2 $(shell sdl2-config --cflags)
LIBS   = $(shell sdl2-config --libs)
TARGET = chip8
SRCS   = main.c chip8.c

$(TARGET): $(SRCS) chip8.h
	$(CC) $(CFLAGS) -o $(TARGET) $(SRCS) $(LIBS)

.PHONY: clean
clean:
	rm -f $(TARGET)
