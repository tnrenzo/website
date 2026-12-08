CC = clang
CFLAGS = -Wall -Wextra -g -fsanitize=address,undefined

server: main.o
	$(CC) $(CFLAGS) -o server.out main.o

main.o: main.c
	$(CC) $(CFLAGS) -c main.c

clean:
	rm *.out *.o
