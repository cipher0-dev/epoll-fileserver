
CC=zig cc
CC_FLAGS=-g -O0 -Wall -Wextra -pedantic

.PHONY: all clean

all: build/helpers.o build/epoll.o build/socket.o build/worker.o build/http.o build/record.o build/main

clean:
	-rm -r build

build/helpers.o: src/helpers.c
	mkdir -p $(@D)
	$(CC) -c $(CC_FLAGS) -o $@ $^

build/epoll.o: src/epoll.c
	mkdir -p $(@D)
	$(CC) -c $(CC_FLAGS) -o $@ $^

build/socket.o: src/socket.c
	mkdir -p $(@D)
	$(CC) -c $(CC_FLAGS) -o $@ $^

build/worker.o: src/worker.c
	mkdir -p $(@D)
	$(CC) -c $(CC_FLAGS) -o $@ $^

build/http.o: src/http.c
	mkdir -p $(@D)
	$(CC) -c $(CC_FLAGS) -o $@ $^

build/record.o: src/record.c
	mkdir -p $(@D)
	$(CC) -c $(CC_FLAGS) -o $@ $^

build/main: build/helpers.o build/epoll.o build/socket.o build/worker.o build/http.o build/record.o src/main.c
	$(CC) $(CC_FLAGS) -o $@ $^
