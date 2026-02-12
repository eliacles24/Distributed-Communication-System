#ifndef DEFINITIONS_H
#define DEFINITIONS_H

#include <stdint.h>
#include "semaphore_v2.h"

/***********************************************************************
 * @Def  : Identifies the read end of a pipe used for IPC between
 *         processes.
 ***********************************************************************/
#define PIPE_READ   0
#define PIPE_WRITE  1

/***********************************************************************
 * @Def  : Pledge status codes used to track alliance negotiation
 *         progress with other realms.
 ***********************************************************************/
#define PLEDGE_ACCEPTED 1
#define PLEDGE_PENDING 0
#define PLEDGE_WAITING_FOR_RESPONSE 3
#define PLEDGE_TIMEOUT -2
#define PLEDGE_REJECTED -1
#define PLEDGE_ABORTED 2

/***********************************************************************
 * @Def  : Generic return and state codes shared across modules.
 ***********************************************************************/
#define OK 1
#define NOT_OK 0
#define IGNORED 0
#define ERROR -1
#define FINISH -1
#define PENDING -1

/***********************************************************************
 * @Def  : Boolean values used for internal flags.
 ***********************************************************************/
#define TRUE 1
#define FALSE 0

/***********************************************************************
 * @Def  : Envoy availability states for mission assignment.
 ***********************************************************************/
#define AVAIL 0
#define BUSY 1

/***********************************************************************
 * @Def  : Packed protocol frame exchanged over the network between
 *         maesters, including checksum for integrity validation.
 ***********************************************************************/
typedef struct __attribute__((__packed__)){
    uint8_t  type;
    uint8_t  origin[20];
    uint8_t  destination[20];
    uint16_t data_length;
    uint8_t  data[275];
    uint16_t checksum;
} ProtocolMessage;

/***********************************************************************
 * @Def  : Binary representation of a product stored in inventory files.
 ***********************************************************************/
typedef struct {
    char name[100];
    int amount;
    float weight;
} BinaryProduct;

/***********************************************************************
 * @Def  : Inventory container holding a dynamic array of products and
 *         the current numbler of stored entries.
 ***********************************************************************/
typedef struct {
    BinaryProduct *products;
    int numProducts;
} Inventory;

/***********************************************************************
 * @Def  : Connection identity of a maester, including its IP address,
 *         listening port, and realm name.
 ***********************************************************************/
typedef struct {
    char *ip;
    int port;
    char *name;
} Connection;

/***********************************************************************
 * @Def  : Relationship state with another maester, including its
 *         connection identity, alliance status, and connectivity flag.
 ***********************************************************************/
typedef struct {
    Connection connection;
    int isAlly;
    int isConnected;
} MaesterRelations;

/***********************************************************************
 * @Def  : Pledge record associated with a realm, storing the realm name
 *         and the current pledge status code.
 ***********************************************************************/
typedef struct {
    char *realmName;
    int status;
} Pledge;

/***********************************************************************
 * @Def  : Tracks pledge-related pending state, including how many
 *         status checks are pending and the mission identifier used.
 ***********************************************************************/
typedef struct {
    int nPledgeStatusPending;
    int typeOfRequest;
    char *mission;
} PledgeTracker;

/***********************************************************************
 * @Def  : Local maester configuration and runtime data, including base
 *         path, known maesters, inventory file, and pledge tracking.
 ***********************************************************************/
typedef struct {
    char *path;
    Connection myMaester;
    int numEnvoys;
    int nMaesters;
    MaesterRelations *otherMaesters;
    char *inventoryFilename;
    int nPledges;
    Pledge *pledges;
    PledgeTracker pledgeTracker;
} Maester;

/***********************************************************************
 * @Def  : Mission context stored in mission lists, including the remote
 *         maester identity, mission type, last processed message, and
 *         extra transfer metadata.
 ***********************************************************************/
typedef struct Missions {
    Connection fromMaester;
    char *extraInfo;
    int missionType;
    int lastMessage;
} Mission;

/***********************************************************************
 * @Def  : Linked list node storing a Mission element and the pointer to
 *         the next node.
 ***********************************************************************/
typedef struct Node {
    Mission element;
    struct Node *next;
} Node;

/***********************************************************************
 * @Def  : Singly linked list container storing Mission nodes, including
 *         element count and stored element type identifier.
 ***********************************************************************/
typedef struct {
	Node *head;
    int count;
} LinkedList;

/***********************************************************************
 * @Def  : Envoy runtime state, including mission identifiers,
 *         external maester identity, queue reference, and position.
 ***********************************************************************/
typedef struct {
    int mission;
    int messageState;
    Connection exMaester;
    int msgQueue;
    int pos;
} EnvoyInfo;

/***********************************************************************
 * @Def  : Global Maester runtime state shared across threads and
 *         processes, including IPC handles, locks, envoy tracking,
 *         and mission list references.
 ***********************************************************************/
typedef struct {
    Maester maester;
    int *exit;
    pthread_mutex_t envoyMutex;
    semaphore terminalMutex;
    semaphore inventoryMutex;
    int serverSocket;
    int msgQueue;
    char **envoyStatus;
    LinkedList *missions;
    pid_t *envoyPid;
    int (*envoyPipes)[2];
    char *lastInventoryRealm;
    int *clientFd;
} MaesterInfo;

#endif // DEFINITIONS_H