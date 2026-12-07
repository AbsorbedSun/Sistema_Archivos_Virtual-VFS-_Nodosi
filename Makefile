CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2 -D_FILE_OFFSET_BITS=64 -D_POSIX_C_SOURCE=200809L \
          -Iinclude -MMD -MP
SRC     = $(wildcard src/*.c)
OBJ     = $(SRC:src/%.c=obj/%.o)
TARGET  = vfs

$(TARGET): $(OBJ)
	$(CC) -o $@ $^

obj/%.o: src/%.c | obj
	$(CC) $(CFLAGS) -c $< -o $@

obj:
	mkdir -p obj

pruebas: $(TARGET)
	./pruebas.sh

pruebas-pdf: $(TARGET)
	./pruebas_pdf.sh

clean:
	rm -rf obj $(TARGET) prueba_pdf

-include $(OBJ:.o=.d)

.PHONY: pruebas pruebas-pdf clean
