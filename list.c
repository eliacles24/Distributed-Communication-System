/***********************************************************************
 * @File    : list.c
 * @Purpose : Implements a linked list structure used to manage
 *            active missions and related search, insertion, and removal
 *            operations.
 * @Author  : Èlia Clavaguera and Alex Verdú
 * @Date    : 14/12/2025
 ***********************************************************************/
#include "list.h"

/***********************************************************************
 * @Name : createMissionElement
 * @Def  : Creates and initializes a Mission structure with the provided
 *         connection and mission information.
 * @Arg  : In  : name = realm name
 *                ip = IP address string
 *                port = port number
 *                infoToAdd = additional mission information
 *                type = mission type identifier
 *                lastMessage = last processed message identifier
 * @Ret  : Returns an initialized Mission structure
 ***********************************************************************/
Mission createMissionElement(char *name, char *ip, int port, char *infoToAdd, int type, int lastMessage) {
    Mission newEl;

    newEl.fromMaester.name = NULL;
    if (name != NULL && strlen(name) > 0) {
        addTextToString(&newEl.fromMaester.name, name, 0);
    } else {
        printR("Null name\n");
    }

    newEl.fromMaester.ip = NULL;
    if (ip != NULL && strlen(ip) > 0) {
        addTextToString(&newEl.fromMaester.ip, ip, 0);
    } else {
        printR("Null ip\n");
    }

    newEl.fromMaester.port = port;
    newEl.extraInfo = NULL;
    addTextToString(&newEl.extraInfo, infoToAdd, 0);

    newEl.missionType = type;
    newEl.lastMessage = lastMessage;

    return newEl;
}

/***********************************************************************
 * @Name : LINKEDLIST_create
 * @Def  : Initializes an empty linked list for storing mission elements.
 * @Arg  : In  : typeOfElement = identifier of the element type stored
 * @Ret  : Returns an initialized LinkedList structure
 ***********************************************************************/
LinkedList LINKEDLIST_create() {
    LinkedList list;

    list.head = NULL;
    list.count = 0;

    return list;
}

/***********************************************************************
 * @Name : LINKEDLIST_destroy
 * @Def  : Destroys a linked list, freeing all nodes and contained
 *         mission elements.
 * @Arg  : In  : list = pointer to LinkedList structure
 ***********************************************************************/
void LINKEDLIST_destroy(LinkedList *list) {
    Node *pCur;
    Node *pNext;

    if (list == NULL) {
        return;
    }

    pCur = list->head;
    while (pCur != NULL) {
        pNext = pCur->next;
        freeMission(&pCur->element);
        free(pCur);
        pCur = pNext;
    }

    list->head = NULL;
    list->count = 0;
}

/***********************************************************************
 * @Name : LINKEDLIST_add
 * @Def  : Appends a mission element to the end of the linked list.
 * @Arg  : In  : list = pointer to LinkedList structure
 *                element = mission element to add
 ***********************************************************************/
void LINKEDLIST_add(LinkedList *list, Mission element) {
    Node *pNew;
    Node *pCur;

    if (list == NULL) {
        printR("List is null\n");
        return;
    }

    pNew = (Node *)malloc(sizeof(Node));
    if (pNew == NULL) {
        printR("Error allocating memory\n");
        return;
    }

    pNew->element = element;
    pNew->next = NULL;

    if (list->head == NULL) {
        list->head = pNew;
    } else {
        pCur = list->head;
        while (pCur->next != NULL) {
            pCur = pCur->next;
        }
        pCur->next = pNew;
    }

    list->count++;
}

/***********************************************************************
 * @Name : LINKEDLIST_remove
 * @Def  : Removes a mission element at a given position from the list.
 * @Arg  : In  : list = pointer to LinkedList structure
 *                position = index of the element to remove
 ***********************************************************************/
void LINKEDLIST_remove(LinkedList *list, int position) {
    Node *pCur;
    Node *pPrev;

    if (list == NULL || list->head == NULL) {
        return;
    }

    if (position < 0 || position >= list->count) {
        return;
    }

    pCur = list->head;
    pPrev = NULL;

    while (position > 0) {
        pPrev = pCur;
        pCur = pCur->next;
        position--;
    }

    if (pPrev == NULL) {
        list->head = pCur->next;
    } else {
        pPrev->next = pCur->next;
    }

    freeMission(&pCur->element);
    free(pCur);

    list->count--;
}

/***********************************************************************
 * @Name : LINKEDLIST_get
 * @Def  : Retrieves a pointer to the mission element at a given position.
 * @Arg  : In  : list = pointer to LinkedList structure
 *                position = index of the element
 * @Ret  : Returns a pointer to the Mission element, or NULL if invalid
 ***********************************************************************/
Mission *LINKEDLIST_get(LinkedList *list, int position) {
    Node *pCur;

    if (list == NULL) {
        return NULL;
    }

    if (position < 0 || position >= list->count) {
        return NULL;
    }

    pCur = list->head;
    while (position > 0 && pCur != NULL) {
        pCur = pCur->next;
        position--;
    }

    if (pCur == NULL) {
        return NULL;
    }

    return &pCur->element;
}

/***********************************************************************
 * @Name : findMissionByName
 * @Def  : Searches for a mission matching a given realm name and type.
 * @Arg  : In  : list = pointer to LinkedList structure
 *                realmName = name of the realm
 *                type = mission type identifier
 *         Out : pos = position index of the mission if found
 * @Ret  : Returns a pointer to the Mission, or NULL if not found
 ***********************************************************************/
Mission *findMissionByName(LinkedList *list, char *realmName, int *pos, int type) {
    Mission *nCurr = NULL;
    Mission *empty = NULL;

    (*pos) = -1;
    if (list == NULL || realmName == NULL) {
        return empty;
    }

    for(int i = 0; i < list->count; i++) {
        nCurr = LINKEDLIST_get(list, i);

        if (nCurr != NULL) {

            if (nCurr->fromMaester.name != NULL && strcmp(nCurr->fromMaester.name, realmName) == 0 && nCurr->missionType == type) {
                (*pos) = i;
                return nCurr;
            }
        }
    }

    return empty;
}

/***********************************************************************
 * @Name : findMissionByIp
 * @Def  : Searches for a mission matching a given IP address and type.
 * @Arg  : In  : list = pointer to LinkedList structure
 *                ip = IP address string
 *                type = mission type identifier
 *         Out : pos = position index of the mission if found
 * @Ret  : Returns a pointer to the Mission, or NULL if not found
 ***********************************************************************/
Mission *findMissionByIp(LinkedList *list, char *ip, int *pos, int type) {
    Mission *nCurr = NULL;
    Mission *empty = NULL;

    (*pos) = -1;
    if (list == NULL || ip == NULL) {
        return empty;
    }

    for(int i = 0; i < list->count; i++) {
        nCurr = LINKEDLIST_get(list, i);

        if (nCurr != NULL) {

            if (nCurr->fromMaester.ip != NULL && strcmp(nCurr->fromMaester.ip, ip) == 0 && nCurr->missionType == type) {
                (*pos) = i;
                return nCurr;
            }
        }
    }

    return empty;
}

/***********************************************************************
 * @Name : findCurrentMissions
 * @Def  : Retrieves all missions associated with a given realm name.
 * @Arg  : In  : list = pointer to LinkedList structure
 *                realmName = name of the realm
 *         Out : matchElements = number of matching missions
 *                positions = array of matching positions
 * @Ret  : Returns an array of Mission pointers, or NULL if none found
 ***********************************************************************/
Mission **findCurrentMissions(LinkedList *list, char *realmName, int *matchElements, int **positions) {
    Mission *nCur;
    (*matchElements) = 0;
    Mission **listMatches = NULL;
    char *pName;

    if (list == NULL || realmName == NULL) {
        return NULL;
    }

    for(int i = 0; i < list->count; i++) {
        nCur = LINKEDLIST_get(list, i);

        if (nCur != NULL) {
            pName = nCur->fromMaester.name;

            if (pName != NULL && strcmp(pName, realmName) == 0) {
                if (listMatches == NULL) {
                    listMatches = (Mission **)malloc(sizeof(Mission*));
                    (*positions) = (int*) malloc (sizeof(int));
                    
                    if (listMatches == NULL) {
                        (*matchElements) = 0;
                        return NULL;
                    }

                } else {

                    Mission **pTmp = (Mission **)realloc(listMatches, sizeof(Mission *) * (*matchElements +1));
                    if (pTmp == NULL) {
                        free(listMatches);
                        (*matchElements) = 0;
                        return NULL;
                    }
                    listMatches = pTmp;
                    (*positions) = (int*) realloc ((*positions), sizeof(int) * (*matchElements +1));

                }

                listMatches[*matchElements] = nCur;
                (*positions)[*matchElements] = i;
                (*matchElements)++;
            }
        }
        
    }

    return listMatches;
}

/***********************************************************************
 * @Name : getAllMissions
 * @Def  : Collects all missions currently stored in the linked list
 *         into a dynamically allocated array.
 * @Arg  : In  : list = pointer to LinkedList structure
 *         Out : totalMissions = number of missions returned
 * @Ret  : Returns an array of Mission structures, or NULL on error
 ***********************************************************************/
Mission *getAllMissions(LinkedList *list, int *totalMissions) {
    Mission *missions = NULL;
    Mission *nCurr = NULL;

    if (list == NULL || totalMissions == NULL) {
        return NULL;
    }

    *totalMissions = 0;

    for (int i = 0; i < list->count; i++) {
        nCurr = LINKEDLIST_get(list, i);
        
        if (nCurr != NULL) {
            Mission *tmp = (Mission *)realloc(missions, sizeof(Mission) * (size_t)(*totalMissions + 1));
            if (tmp == NULL) {
                printR("Returning null due to error reallocating memory\n");
                free(missions);
                *totalMissions = 0;
                return NULL;
            }
            missions = tmp;

            missions[*totalMissions] = *nCurr;
            (*totalMissions)++;
        }
    }

    return missions;
}