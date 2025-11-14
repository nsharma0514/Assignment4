CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2

SOURCES = main.c bpt.c
OBJECTS = main.o bpt.o
TARGET  = bpt_cli

.PHONY: all run clean test

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) $(OBJECTS) -o $(TARGET)

%.o: %.c bpt.h
	$(CC) $(CFLAGS) -c $< -o $@

run: all
	./$(TARGET) --order 4

clean:
	rm -f $(OBJECTS) $(TARGET)

test: all
	bash ./test_basic.sh
