CC = gcc
CFLAGS = -Wall -Wextra -pthread
CILJ = log_sistem
OBJEKTI = main.o log_sistem.o

$(CILJ): $(OBJEKTI)
	$(CC) $(CFLAGS) -o $(CILJ) $(OBJEKTI)

main.o: main.c log_sistem.h
	$(CC) $(CFLAGS) -c main.c

log_sistem.o: log_sistem.c log_sistem.h
	$(CC) $(CFLAGS) -c log_sistem.c

clean:
	rm -f $(OBJEKTI) $(CILJ)
