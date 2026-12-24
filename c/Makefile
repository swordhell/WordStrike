CC      = cc
CFLAGS  = -O2 -Wall -Wextra -std=c11
LDFLAGS = -lm
TARGET  = wordstrike

all: $(TARGET)

$(TARGET): wordstrike.c
	$(CC) $(CFLAGS) wordstrike.c -o $(TARGET) $(LDFLAGS)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all run clean
