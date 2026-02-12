# Makefile for SO project

CFLAGS = -Wall -Wextra -lpthread -ggdb 

# Target executable
all: program

# Link object files to create the final executable
program: maester.o missions.o fileHandler.o memoryHandler.o helper.o terminal.o trade.o messages.o maesterServer.o list.o envoy.o messageQueue.o envoyComunication.o semaphore_v2.o
	gcc maester.o missions.o fileHandler.o memoryHandler.o helper.o terminal.o trade.o messages.o maesterServer.o list.o envoy.o messageQueue.o envoyComunication.o semaphore_v2.o -o program $(CFLAGS)

# Compile maester.c into maester.o
maester.o: maester.c missions.h fileHandler.h memoryHandler.h helper.h terminal.h trade.h messages.h maesterServer.h list.h envoy.h messageQueue.h envoyComunication.h
	gcc -c maester.c $(CFLAGS)

# Compile missions.c into missions.o
missions.o: missions.c missions.h
	gcc -c missions.c $(CFLAGS)

# Compile fileHandler.c into fileHandler.o
fileHandler.o: fileHandler.c fileHandler.h
	gcc -c fileHandler.c $(CFLAGS)

# Compile memoryHandler.c into memoryHandler.o
memoryHandler.o: memoryHandler.c memoryHandler.h
	gcc -c memoryHandler.c $(CFLAGS)

# Compile helper.c into helper.o
helper.o: helper.c helper.h
	gcc -c helper.c $(CFLAGS)

# Compile terminal.c into terminal.o
terminal.o: terminal.c terminal.h
	gcc -c terminal.c $(CFLAGS)

# Compile trade.c into trade.o
trade.o: trade.c trade.h
	gcc -c trade.c $(CFLAGS)

# Compile messages.c into messages.o
messages.o: messages.c messages.h
	gcc -c messages.c $(CFLAGS)

# Compile maesterServer.c into maesterServer.o
maesterServer.o: maesterServer.c maesterServer.h
	gcc -c maesterServer.c $(CFLAGS)

# Compile list.c into list.o
list.o: list.c list.h
	gcc -c list.c $(CFLAGS)

# Compile envoy.c into envoy.o
envoy.o: envoy.c envoy.h
	gcc -c envoy.c $(CFLAGS)

# Compile messageQueue.c into messageQueue.o
messageQueue.o: messageQueue.c messageQueue.h
	gcc -c messageQueue.c $(CFLAGS)

# Compile envoyComunication.c into envoyComunication.o
envoyComunication.o: envoyComunication.c envoyComunication.h
	gcc -c envoyComunication.c $(CFLAGS)

# Compile semaphore_v2.c into semaphore_v2.o
semaphore_v2.o: semaphore_v2.c semaphore_v2.h
	gcc -c semaphore_v2.c $(CFLAGS)

# Clean up build artifacts
clean:
	rm -f *.o program.exe program
