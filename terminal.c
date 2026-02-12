/***********************************************************************
*
* @File    : terminal.c
* @Purpose : Handles terminal input/output and command execution for
*            the Maester's interactive command interface
* @Author  : Èlia Clavaguera and Alex Verdú
* @Date    : 26/10/2025
*
***********************************************************************/
#include "terminal.h"


/***********************************************************************
*
* @Name: listRealms
* @Def : Displays a list of all known realms including the local
*        Maester and all connected other Maesters
* @Arg : In  : maesterInfo = pointer to MaesterInfo structure containing
*                            realm information
*        Out : None
* @Ret : None (void function)
*
***********************************************************************/
void listRealms(MaesterInfo *maesterInfo) {
    char *buffer = NULL;
    char *status;

    // Display local Maester's realm
    asprintf(&buffer, "\t- %s\n", maesterInfo->maester.myMaester.name);
    printF(buffer, maesterInfo);
    free(buffer);

    // Display all connected other Maesters' realms
    for (int i = 1; i < maesterInfo->maester.nMaesters; i++) {

        if (!maesterInfo->maester.otherMaesters[i].isConnected) {
            asprintf(&status, "DISCONNECTED");
        } else if (maesterInfo->maester.otherMaesters[i].isAlly) {
            asprintf(&status, "ALLIED");
        } else {
            asprintf(&status, "NOT ALLIED");
        }

        asprintf(&buffer, "\t- %-15s: %s\n\n", maesterInfo->maester.otherMaesters[i].connection.name, status);
        printF(buffer, maesterInfo);
        free(buffer);
        free(status);

    }
}

/***********************************************************************
 * @Name : pledgeStatus
 * @Def  : Requests and displays the current pledge status information.
 * @Arg  : In  : maesterInfo = pointer to MaesterInfo structure
 ***********************************************************************/
void pledgeStatus(MaesterInfo *maesterInfo) {

    if (maesterInfo->maester.nPledges == 0) {
        printF("You have no pledges awaiting or accepted.\n", maesterInfo);
        return;
    }

    askPledgeEnvoysForUpdate(maesterInfo, TYPE_PLEDGE_STATUS, NULL);
}

/***********************************************************************
*
* @Name: findMaxLength
* @Def : Calculates the maximum length among all product names in the
*        inventory to enable proper column alignment in display
* @Arg : In  : inventory = pointer to Inventory structure containing
*                          product data
*        Out : None
* @Ret : Returns the maximum product name length plus 2 for padding
*
***********************************************************************/
int findMaxLength(Inventory *inventory) {
    int maxLength = 0;

    // Find the longest product name for table formatting
    for (int i = 0; i < inventory->numProducts; i++) {
        int length = strlen(inventory->products[i].name);
        if (length > maxLength) {
            maxLength = length;
        }
    }

    // Add padding for table column spacing
    return maxLength + 2;

}

/***********************************************************************
*
* @Name: listProducts
* @Def : Displays the complete inventory in a formatted table showing
*        product names, values, and weights
* @Arg : In  : inventory = pointer to Inventory structure containing
*                          all products to display
*        Out : None
* @Ret : None (void function)
*
***********************************************************************/
void listProducts(Inventory *inventory, semaphore *terminalMutex) {
    char *buffer = NULL;
    int i = 0, maxLength;
    int valueLength = 14, weightLength = 15;

    // Calculate column width based on longest product name
    maxLength = findMaxLength(inventory);


    SEM_wait(terminalMutex);
    // Print table header with proper column alignment
    asprintf(&buffer, "--- Trade Ledger ---\n"
        "%-*s| Value (Gold) | Weight (Stone)\n"
        "-----------------------------------------------------\n", maxLength, "Item");
    if (write(STDOUT_FILENO, buffer, strlen(buffer)) < 0) {
        writeError();
    }
    free(buffer);

    // Display each product with formatted columns
    for (i = 0; i < inventory->numProducts; i++) {
        asprintf(&buffer, "%-*s|%-*d|%-*.1f\n", maxLength, inventory->products[i].name, valueLength, inventory->products[i].amount, weightLength, inventory->products[i].weight);
        if (write(STDOUT_FILENO, buffer, strlen(buffer)) < 0) {
            writeError();
        }
        free(buffer);
    }

    // Print table footer with total count
    asprintf(&buffer, "-----------------------------------------------------\n"
        "Total Entries: %d\n\n", inventory->numProducts);
    if (write(STDOUT_FILENO, buffer, strlen(buffer)) < 0) {
        writeError();
    }
    SEM_signal(terminalMutex);

    
    free(buffer);

}

/***********************************************************************
*
* @Name: manageExit
* @Def : Validates EXIT command and prints message.
* @Arg : In  : nWords      = number of words used in the command
*              maesterName = name of the current Maester
*        Out : None
* @Ret :  0 on successful EXIT, -1 if an extra parameter was provided
*
***********************************************************************/
int manageExit(int nWords, char *maesterName) {
    char *buffer;

    //check if there are more parameters than 'exit'
    if (nWords > 1) {
        asprintf(&buffer, "EXIT command does not require additional parameters.\n");
        if (write(STDOUT_FILENO, buffer, strlen(buffer)) < 0) {
            writeError();
        }
        free(buffer);
        return -1;
    } else {    //properly exit
        asprintf(&buffer, "Maester of %s signs off. The ravens rest.\n", maesterName);
        if (write(STDOUT_FILENO, buffer, strlen(buffer)) < 0) {
            writeError();
        }
        free(buffer);
        return 0;
    }

}

/***********************************************************************
*
* @Name: checkStartTrade
* @Def : Validates and dispatches the START TRADE <REALM> command.
* @Arg : In  : words       = array of words used in the command
*              maesters    = array of known MaesterRelations (realms)
*              nMaesters   = number of known realms
*              info        = pointer to MaesterInfo with inventory/path
*        Out : None
* @Ret : None
*
***********************************************************************/
int checkStartTrade(char **words, MaesterRelations *maesters, int nMaesters, MaesterInfo *info, int nWords, char *command) {
    int maesterPos = realmExists(maesters, nMaesters, words[2]);
    
    if (strcasecmp(words[1], "TRADE") == 0) {
        if (maesterPos != 0) {
            if (nWords == 3) {
                if (info->lastInventoryRealm == NULL) {
                    printF("No products available. Use LIST PRODUCTS <REALM> first.\n", info);
                } else if (strcasecmp(info->lastInventoryRealm, maesters[maesterPos].connection.name) != 0) {
                    printF("The last products you listed are from a different realm. Use LIST PRODUCTS <REALM> first.\n", info);
                } else if (info->maester.otherMaesters[maesterPos].isConnected == 0) {
                    printF("The realm you are trying to trade with is not connected.\n", info);
                } else if (checkEnvoyAvail(info) == -1) {
                    // Skip, no print needed.
                } else {
                    //load inventory from last listed realm
                    for (int i = 0; info->lastInventoryRealm[i]; i++) {
                        info->lastInventoryRealm[i] = tolower(info->lastInventoryRealm[i]);
                    }
                    for (int i = 0; info->lastInventoryRealm[i]; i++) {
                        info->lastInventoryRealm[i] = tolower(info->lastInventoryRealm[i]);
                    }
                    char *fullInventoryPath = NULL;
                    asprintf(&fullInventoryPath, "data%s/%s_stock.db", info->maester.path, info->lastInventoryRealm);
                    Inventory inventory = readInventoryFile(fullInventoryPath);
                    startTradeMenu(&inventory, maesters[maesterPos].connection, info->maester.path, info->exit, info, command);
                    free(fullInventoryPath);
                    free(inventory.products);
                    return 1;
                }
                
            } else {
                write(STDOUT_FILENO, "START TRADE <REALM> requires only the realm name as parameter.\n", strlen("START TRADE <REALM> requires only the realm name as parameter.\n"));
            }
        }
    } else {
        if (write(STDOUT_FILENO, "Did you mean START TRADE <REALM>?", strlen("Did you mean START TRADE <REALM>?")) < 0) {
            writeError();
        }
    }

    return 1;
}

/***********************************************************************
*
* @Name: checkList
* @Def : Handles LIST REALMS / LIST PRODUCTS / LIST PRODUCTS <REALM>.
* @Arg : In  : words       = array of words used in the command
*              nWords      = number of words
*              maesterInfo = pointer to MaesterInfo with realms/inventory
*        Out : None
* @Ret : None
*
***********************************************************************/
int checkList(char **words, int nWords, MaesterInfo *maesterInfo, char *command) {
    int iRealmExists;

    if (strcasecmp(words[1], "REALMS") == 0) {
        if (nWords == 2) {
            listRealms(maesterInfo);
        } else {
            write(STDOUT_FILENO, "LIST REALMS does not require additional parameters.\n", strlen("LIST REALMS does not require additional parameters.\n"));
        }
    } else if (strcasecmp(words[1], "PRODUCTS") == 0) {
        if (nWords == 2) {
            char *path = NULL;
            asprintf(&path, "data%s/%s", maesterInfo->maester.path, maesterInfo->maester.inventoryFilename);
            SEM_wait(&maesterInfo->inventoryMutex);
            Inventory inventory = readInventoryFile(path);
            SEM_signal(&maesterInfo->inventoryMutex);
            free(path);

            listProducts(&inventory, &maesterInfo->terminalMutex);
            if (inventory.products != NULL) {
                free(inventory.products);
                inventory.products = NULL;
            }

        } else {
            iRealmExists = realmExists(maesterInfo->maester.otherMaesters, maesterInfo->maester.nMaesters, words[2]);
            
            if (nWords == 3 && iRealmExists > 0) {
                if (maesterInfo->maester.otherMaesters[iRealmExists].isConnected == 0) {
                    printF("The realm you are trying to list products from is not connected.\n", maesterInfo);
                    return 1;
                }
                initiateMission(command, maesterInfo);
                return 1;
            } else {
                if (iRealmExists > 0) {
                    write(STDOUT_FILENO, "LIST PRODUCTS <REALM> requires only the realm name as parameter.\n", strlen("LIST PRODUCTS <REALM> requires only the realm name as parameter.\n"));
                } else {
                    printF("This realm doesn't exist\n", maesterInfo);
                }
            }
                
        }
        
    } else {
        if (write(STDOUT_FILENO, "Did you mean LIST REALMS/PRODUCTS?\n", strlen("Did you mean LIST REALMS/PRODUCTS?\n")) < 0) {
            writeError();
        }
    }
    
    return 1;
}

/***********************************************************************
*
* @Name: checkPledge
* @Def : Handles PLEDGE STATUS, PLEDGE RESPOND <REALM> ACCEPT/REJECT,
*        or PLEDGE <REALM> (initiate pledge).
* @Arg : In  : words       = array of words used in the command
*              nWords      = number of words
*              maesterInfo = pointer to MaesterInfo with realms
*        Out : None
* @Ret : None
*
***********************************************************************/
int checkPledge(char **words, int nWords, MaesterInfo *maesterInfo, char *command) {

    if (strcasecmp(words[1], "STATUS") == 0) {
        if (nWords == 2) {
            pledgeStatus(maesterInfo);
            return 0;
        } else {
            write(STDOUT_FILENO, "PLEDGE STATUS does not require additional parameters.\n", strlen("PLEDGE STATUS does not require additional parameters.\n"));
        }
    } else if (strcasecmp(words[1], "RESPOND") == 0) {
        if (checkMinWords(nWords, "Did you mean PLEDGE RESPOND <REALM> ACCEPT/REJECT?", 4) == 0) {
            int realm = realmExists(maesterInfo->maester.otherMaesters, maesterInfo->maester.nMaesters, words[2]);
            if (realm != 0) {
                if ((strcasecmp(words[3], "ACCEPT") != 0) && (strcasecmp(words[3], "REJECT") != 0)) {
                    if (write(STDOUT_FILENO, "You can only ACCEPT or REJECT a pledge\n", strlen("You can only ACCEPT or REJECT a pledge\n")) < 0) {
                        writeError();
                    }
                } else {
                    startPledgeRespond(maesterInfo, words[3], realm);
                }
            }
        }
    } else {
        int realm = realmExists(maesterInfo->maester.otherMaesters, maesterInfo->maester.nMaesters, words[1]);
        if (realm != 0) {
            if (nWords == 2) {
                printF("PLEDGE <REALM> requires the name of the sigil file!\n", maesterInfo);
            } else {
                if (!fileExists(words[2], maesterInfo)) {
                    printF("The provided sigil file does not exist!\n", maesterInfo);
                    return 1;
                }
                initiateMission(command, maesterInfo);
            }
        } else {
            printF("The pledge is hereby withdrawn.\n", maesterInfo);
        }
    }

    return 1;
}

/***********************************************************************
*
* @Name: executeCommand
* @Def : Parses and executes terminal commands including LIST, PLEDGE,
*        START, ENVOY, and EXIT operations
* @Arg : In  : command = string containing the command to execute
*              maesterInfo = pointer to MaesterInfo structure with
*                            realm and inventory data
*        Out : None
* @Ret : None
*
***********************************************************************/
void executeCommand(char *command, MaesterInfo *maesterInfo) {
    char **words = NULL;
    int nWords = 0;
    char *buffer = NULL;
    int printMenu = 1;

    // Split command into individual words for parsing
    words = splitStringFromIndex(command, 0, &nWords);

    //check that input wasn't empty
    if (words != NULL && nWords > 0) {

        //diferentiate through exit, envoy, start, list and pledge, and call corresponding funcitons
        if (strcasecmp(words[0], "EXIT") == 0) {
            if (manageExit(nWords, maesterInfo->maester.myMaester.name) == 0) {
                *(maesterInfo->exit) = 1;
                if (maesterInfo->serverSocket != -1) {
                    shutdown(maesterInfo->serverSocket, SHUT_RDWR);
                }
                printMenu = 0;
            }
        } else if (strcasecmp(words[0], "ENVOY") == 0) {

            if (checkMinWords(nWords, "", 2) == 0 && strcasecmp(words[1], "STATUS") == 0) {
                if (nWords == 2) {
                    askPledgeEnvoysForUpdate(maesterInfo, TYPE_ENVOY_STATUS, NULL);
                    printMenu = 0;
                } else {
                    write(STDOUT_FILENO, "ENVOY STATUS does not require additional parameters.\n", strlen("ENVOY STATUS does not require additional parameters.\n"));
                }
            } else {
                asprintf(&buffer, "Did you mean ENVOY STATUS?\n");
                printF(buffer, maesterInfo);
            }

        } else if (strcasecmp(words[0], "START") == 0) {

            if (checkMinWords(nWords, "Did you mean START TRADE <REALM>?", 3) == 0) {
                printMenu = checkStartTrade(words, maesterInfo->maester.otherMaesters, maesterInfo->maester.nMaesters, maesterInfo, nWords, command);
            }

        } else if  (strcasecmp(words[0], "LIST") == 0) {
            
            if (checkMinWords(nWords, "Did you mean LIST REALMS/PRODUCTS?", 2) == 0) {
                printMenu = checkList(words, nWords, maesterInfo, command);
            }

        } else if (strcasecmp(words[0], "PLEDGE") == 0) {
            
            if (checkMinWords(nWords, "Did you mean PLEDGE STATUS/RESPOND/<realm>?", 2) == 0) {
                printMenu = checkPledge(words, nWords, maesterInfo, command);
            }

        } else {
            asprintf(&buffer, "Unkown command.\n");
            printF(buffer, maesterInfo);
        }
    }

    //free allocated memory
    if (words != NULL) {
        for (int i = 0; i < nWords; i++) {
            free(words[i]);
        }
        free(words);
        words = NULL;
    }

    if (buffer != NULL) {
        free(buffer);
        buffer = NULL;
    }

    if (printMenu) {
        printF("$ ", maesterInfo);
    }

}

/***********************************************************************
*
* @Name: readFromTerminal
* @Def : Thread that reads from terminal and executes the user commands.
         Case insensitive
* @Arg : In  : arg = void* cast of MaesterInfo*
*        Out : None
* @Ret : Pointer always returned as NULL (pthread signature)
*
***********************************************************************/
void* readFromTerminal(void *arg) {
    MaesterInfo *maesterInfo = (MaesterInfo *)arg;
    int size = 0;
    char *input = NULL;

    printF("$ ", maesterInfo);

    do {
        if (input != NULL) {
            free(input);
            input = NULL;
        }
        size = 0;
        
        //read from terminal buffer
        int readResult = readUpToChar(STDIN_FILENO, &input, '\n', &size);
        if (readResult < 0) {
            break;
        }
        //call function that manages the command
    
        if (!*(maesterInfo->exit)) {
            executeCommand(input, maesterInfo);
        }
        
    } while (strcasecmp(input, "EXIT") != 0 && !*(maesterInfo->exit));

    if (input != NULL) {
        free(input);
        input = NULL;
    }

    return NULL;
}