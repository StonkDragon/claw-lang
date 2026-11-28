SRCS=$(shell find . -name '*.c')
OBJS=$(SRCS:.c=.o)
TARGET=claw-cli
LIBS=-lm -lffi
CFLAGS=-Wall -g -O0 -fPIE
LDFLAGS=-Wall -g -O0 -fPIE

# macOSX: CFLAGS+=-I/opt/homebrew/opt/libffi/include -L/opt/homebrew/opt/libffi/lib
ifneq ($(shell uname), Darwin)
	CFLAGS+=-I/usr/include/ffi
	LDFLAGS+=-L/usr/lib -rdynamic
else
	CFLAGS+=-I/opt/homebrew/opt/libffi/include
	LDFLAGS+=-L/opt/homebrew/opt/libffi/lib
endif

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) -o $@ $^ $(CFLAGS) $(LDFLAGS) $(LIBS)

%.o: %.c
	$(CC) -c $< -o $@ $(CFLAGS)

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
