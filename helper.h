#ifndef HELPER_H
#define HELPER_H

#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <sys/wait.h>
#include <ctype.h>

#include "definitions.h"
#include "semaphore_v2.h"

#define printR(buffer) write(STDERR_FILENO, buffer, strlen(buffer))

void printF(char *buffer, MaesterInfo *info);

void writeError();
void readError();

void addCharToString(char **string, int *size, char newChar);
int addTextToString(char **string, char *additionalText, int size);
int readUpToChar(int file, char **string, char finalChar, int *stringSize);

char *stringToUpperCopy(const char *str);
char **splitStringFromIndex(char *string, int nToSkip, int *nWords);

int checkMinWords(int nWords, char *string, int wantedWords);
long getFileSize(char *path);

int realmExists(MaesterRelations *maesters, int nMaesters, char *nameToFind);
int realmPosByRoute(char *ip, int port, MaesterInfo *maesterInfo);
void makeConnectionCopy(Connection *con, Connection toCopy);
void setNewAlliance(MaesterRelations *maester, char *ip, int port);

int productisAvailable(BinaryProduct *products, int numProducts, char *prodName, int amount);
void printInventory(Inventory *inventory, MaesterInfo *info, char *otherRealm);

char *getRealmNameByIPPort(char *ip, int port, MaesterInfo *maesterInfo);
void modifyPledge(MaesterInfo *info, int posMaester, int status);

int constructSemaphores(MaesterInfo *info, key_t terminalKey, key_t inventoryKey);

#endif // HELPER_H