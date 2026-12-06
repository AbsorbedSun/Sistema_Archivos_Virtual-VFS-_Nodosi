CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2 -D_FILE_OFFSET_BITS=64 -D_POSIX_C_SOURCE=200809L
OBJS    = main.o comandos.o disco.o bitmap.o inodo.o directorio.o
TARGET  = vfs

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c disco.h bitmap.h inodo.h directorio.h comandos.h
	$(CC) $(CFLAGS) -c $<

pruebas: $(TARGET)
	./pruebas.sh

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean pruebas
