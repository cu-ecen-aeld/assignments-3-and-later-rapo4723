#CROSS_COMPILE := aarch64-none-linux-gnu-
CC ?= gcc
SRC := writer.c
TARGET := writer

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(SRC) -o $(TARGET)

clean:
	rm -f $(TARGET) *.o
