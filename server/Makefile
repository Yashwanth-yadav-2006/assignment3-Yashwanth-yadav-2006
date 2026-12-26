CROSS_COMPILE ?=
ifeq ($(origin CC), default)
    CC := $(CROSS_COMPILE)gcc
endif
CFLAGS ?= -Wall -Werror -g
LDFLAGS ?=

TARGET := aesdsocket
SRCS := aesdsocket.c
OBJS := $(SRCS:.c=.o)

.PHONY: all default clean

default: all

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(TARGET) $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) $(OBJS)
