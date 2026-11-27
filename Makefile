SRCS=$(shell find . -name '*.c')
OBJS=$(SRCS:.c=.o)
TARGET=claw-cli
LIBS=-lm -lffi
CFLAGS=-Wall -ggdb -O0 -pie -fPIE

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) -o $@ $^ $(CFLAGS) $(LIBS)
	rm -f $(OBJS)

%.o: %.c
	$(CC) -c $< -o $@ $(CFLAGS) $(LIBS)

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
