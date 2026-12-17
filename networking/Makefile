CC=gcc
CFLAGS=-Wall -Wextra -O2 -std=gnu99 -g -Wno-deprecated-declarations
LDFLAGS=-lcrypto

all: client server

client: client.c sham.h logging.h
	$(CC) $(CFLAGS) client.c -o client $(LDFLAGS)

server: server.c sham.h logging.h
	$(CC) $(CFLAGS) server.c -o server $(LDFLAGS)

clean:
	rm -f client server *.o *~ server_log.txt client_log.txt recv_file.tmp
