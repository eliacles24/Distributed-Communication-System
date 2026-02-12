#ifndef LIST_H
#define LIST_H
#define _GNU_SOURCE

#include "definitions.h"
#include "helper.h"
#include "memoryHandler.h"

Mission createMissionElement(char *name, char *ip, int port, char *infoToAdd, int type, int lastMessage);

LinkedList LINKEDLIST_create();
void LINKEDLIST_destroy(LinkedList *list);

void LINKEDLIST_add(LinkedList *list, Mission element);
void LINKEDLIST_remove(LinkedList *list, int position);
Mission *LINKEDLIST_get(LinkedList *list, int position);

Mission **findCurrentMissions(LinkedList *list, char *realmName, int *matchElements, int **positions);

Mission *findMissionByName(LinkedList *list, char *realmName, int *pos, int type);
Mission *findMissionByIp(LinkedList *list, char *ip, int *pos, int type);

Mission *getAllMissions(LinkedList *list, int *totalMissions);

void LINKEDLIST_printStatus(const LinkedList *list);

#endif // LIST_H