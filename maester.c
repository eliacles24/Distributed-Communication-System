/***********************************************************************
*
* @File    : maester.c
* @Purpose : Main entry point for the Maester process. This module
*            initializes configuration and inventory data, sets up
*            IPC mechanisms (sockets, message queues, semaphores),
*            launches worker threads and envoys, and coordinates
*            shutdown on user request or signal reception.
* @Author  : Èlia Clavaguera and Alex Verdú
* @Date    : 26/10/2025
*
***********************************************************************/
#define _GNU_SOURCE

#include "definitions.h"
#include "fileHandler.h"
#include "helper.h"
#include "terminal.h"
#include "maesterServer.h"
#include "list.h"
#include "envoy.h"
#include "envoyComunication.h"
#include "messageQueue.h"
#include "semaphore_v2.h"
#include "memoryHandler.h"

void startSignals();
int startInfo(MaesterInfo *info, char *configFile, char *inventoryFile);

void SIGINT_handler(int signum __attribute__((unused)));
void SIGUSR1_handler(int signum __attribute__((unused))); 
int initSemaphores(MaesterInfo *info);
int destroySemaphores(MaesterInfo *info);

int exitFlag = 0;
int serverSocket = -1;
pthread_t terminal;
pthread_t envoyComunication;
/***********************************************************************
* @Name : main
* @Def  : Program entry point. Validates arguments, initializes the
*         Maester runtime environment, spawns threads and envoys,
*         accepts incoming protocol messages, and coordinates an
*         orderly shutdown when termination is requested.
* @Arg  : In    : argc = number of command-line arguments
*                   argv = array of arguments:
*                       argv[1] -> configuration file
*                       argv[2] -> inventory file´
*         Out   : None
* @Ret  : 0 on normal termination
***********************************************************************/
int main(int argc, char **argv) {
    char *buffer = NULL;
    MaesterInfo maesterInfo;

    //Initializes the main struct, as well as the linked list
    initMaesterInfo(&maesterInfo);
    LinkedList ongoingMissions = LINKEDLIST_create();                                         //Queue with ongoing message exchanges (not envoys)

    if (argc != 3) {
        if (printR("To compile the program: ./program <maester.dat> <maester_stock.db>\n") < 0) {
            writeError();
        }
    } else {
        
        startSignals();
        if (startInfo(&maesterInfo, argv[1], argv[2]) > 0) {
            
            maesterInfo.missions = &ongoingMissions;

            if (asprintf(&buffer, "Maester of %s initialized. The board is set.\n", maesterInfo.maester.myMaester.name) != -1) {
                write(STDOUT_FILENO, buffer, strlen(buffer));
                free(buffer);
            }

            serverSocket = openConnection(maesterInfo.maester.myMaester.port);
            maesterInfo.serverSocket = serverSocket;                                                    // Update after socket is created

            if (serverSocket == -1) {
                printR("Error opening server socket\n");
            } else {
                key_t terminalKey = keyCreation(&maesterInfo, SEMAPHORE_TERMINAL);
                key_t inventoryKey = keyCreation(&maesterInfo, SEMAPHORE_INVENTORY);

                if (constructSemaphores(&maesterInfo, terminalKey, inventoryKey) == 0) {
                    if (initSemaphores(&maesterInfo) == 0) {
                        
                        maesterInfo.msgQueue = createMessageQueue(&maesterInfo);
                        startEnvoys(&maesterInfo);

                        pthread_create(&terminal, NULL, readFromTerminal, &maesterInfo);
                        pthread_create(&envoyComunication, NULL, envoyComunicationProtocol, &maesterInfo);
                        
                        while (!exitFlag) {
                            int fdClient = accept(serverSocket, NULL, NULL);
                            if (fdClient >= 0) {
                                maesterInfo.clientFd = &fdClient;
                                ProtocolMessage message;
                               int n = read(fdClient, &message, sizeof(ProtocolMessage));

                               if (n == sizeof(ProtocolMessage)) {
                                    manageMessage(message, &maesterInfo);
                                } else {
                                    printF("Error reading full message from socket\n", &maesterInfo);
                                }
                                close(fdClient);
                                maesterInfo.clientFd = NULL;
                            }
                        }

                        //User put exit in terminal
                        pthread_join(terminal, NULL);
                        pthread_kill(envoyComunication, SIGUSR1);  
                        pthread_join(envoyComunication, NULL);
                        stopAllEnvoys(&maesterInfo);
                        waitForEnvoys(&maesterInfo);
                        msgctl(maesterInfo.msgQueue, IPC_RMID, NULL);
                        destroySemaphores(&maesterInfo);
                    }               
                }
                
            }
        }
        
        sendDisconnectionMessage(&maesterInfo);
        freeMemory(maesterInfo);
        closePID(&serverSocket);
        LINKEDLIST_destroy(&ongoingMissions);
    }

    return 0;
}

/***********************************************************************
* @Name : startSignals
* @Def  : Installs signal handlers used by the Maester process.
*         SIGINT triggers termination, SIGUSR1 is used to interrupt
*         blocking threads.
***********************************************************************/
void startSignals() {

    struct sigaction sa;
    sa.sa_handler = SIGINT_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;  
    sigaction(SIGINT, &sa, NULL);

    struct sigaction sa_usr1;
    sa_usr1.sa_handler = SIGUSR1_handler;
    sigemptyset(&sa_usr1.sa_mask);
    sa_usr1.sa_flags = 0;
    sigaction(SIGUSR1, &sa_usr1, NULL);

}

/***********************************************************************
 * @Name : startInfo
 * @Def  : Loads configuration and inventory data and initializes the
 *         main runtime fields of the MaesterInfo structure.
 * @Arg  : In  : info = pointer to MaesterInfo structure to initialize
 *                configFile = configuration file name
 *                inventoryFile = inventory file name
 *         Out : info = initialized MaesterInfo structure
 * @Ret  : Returns 1 if initialization succeeds, 0 otherwise
 ***********************************************************************/
int startInfo(MaesterInfo *info, char *configFile, char *inventoryFile) {
    char *path = NULL;

    info->serverSocket = serverSocket;
    info->exit = &exitFlag;

    asprintf(&path, "data/%s", configFile);
    readConfigFile(path, &info->maester);
    free(path);

    info->maester.inventoryFilename = inventoryFile;
    char *inventoryPath = NULL;
    asprintf(&inventoryPath, "data%s/%s", info->maester.path, inventoryFile);
    Inventory inventory = readInventoryFile(inventoryPath);
    free(inventoryPath);

    info->envoyPipes = NULL;
    info->envoyPid = NULL;

    pthread_mutex_init(&info->envoyMutex, NULL);

    info->lastInventoryRealm = NULL;
    
    if (info->maester.path != NULL && info->maester.myMaester.ip != NULL && info->maester.myMaester.name != NULL && inventory.products != NULL) {
        free(inventory.products);
        return 1;
    }

    return 0;
}

/***********************************************************************
* @Name : SIGINT_handler
* @Def  : Handles SIGINT (Ctrl+C). This handler does not perform full
*         cleanup; it only requests termination by setting a global
*         flag and closing the server socket to unblock accept().
* @Arg  : In  : signum = received signal number (unused)
* @Note : Only async-signal-safe operations are performed here.
***********************************************************************/
void SIGINT_handler(int signum __attribute__((unused))) {
    if (write(STDOUT_FILENO, "Exiting...\n", strlen("Exiting...\n")) < 0) {
        writeError();
    }
    exitFlag = 1;
    if (serverSocket != -1) close(serverSocket);
    pthread_kill(terminal, SIGUSR1);
    pthread_kill(envoyComunication, SIGUSR1);
}

/***********************************************************************
* @Name : SIGUSR1_handler
* @Def  : Empty handler used solely to interrupt blocking system calls
*         in threads (e.g., read or accept).
***********************************************************************/
void SIGUSR1_handler(int signum __attribute__((unused))) {
    // Used to interrupt the threads.
}

/***********************************************************************
 * @Name : initSemaphores
 * @Def  : Initializes semaphores used to protect terminal output and
 *         inventory access in the Maester process.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *         Out : info = structure with initialized semaphores
 * @Ret  : Returns 0 on success, -1 on failure
 ***********************************************************************/
int initSemaphores(MaesterInfo *info) {
    if (SEM_init(&info->terminalMutex, 1) < 0) {
        printR("Error initializing terminal semaphore\n");
        return -1;
    }

    if (SEM_init(&info->inventoryMutex, 1) < 0) {
        printR("Error initializing inventory semaphore\n");
        return -1;
    }

    return 0;
}

/***********************************************************************
 * @Name : destroySemaphores
 * @Def  : Destroys previously initialized semaphores before program
 *         termination.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 * @Ret  : Returns 0 on success, -1 on failure
 ***********************************************************************/
int destroySemaphores(MaesterInfo *info) {
    if (SEM_destructor(&info->terminalMutex) < 0) {
        printR("Error destroying terminal semaphore\n");
        return -1;
    }

    if (SEM_destructor(&info->inventoryMutex) < 0) {
        printR("Error destroying inventory semaphore\n");
        return -1;
    }

    return 0;
}