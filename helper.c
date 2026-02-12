/***********************************************************************
* @File    : helper.c
* @Purpose : Provides utility functions
* @Author  : Èlia Clavaguera and Alex Verdú
* @Date    : 26/10/2025
***********************************************************************/
#include "helper.h"

/***********************************************************************
*
* @Name: addCharToString
* @Def : Appends a single character to a heap-allocated string buffer,
*        growing the buffer as needed and updating its current size.
* @Arg : In  : string  = address of the char* buffer to grow/append to
*              size    = address of the current string length counter
*              newChar = character to append (may be '\0')
*        Out : string  = reallocated buffer with appended character
*              size    = incremented to reflect the new length
* @Ret : None (void function)
*
***********************************************************************/
void addCharToString(char **string, int *size, char newChar) {
    
    if (*string == NULL) {
        *string = (char*) malloc(sizeof(char));
        if (*string == NULL) {
            printR("Couldn't allocate memory");
            return;
        }
    } else {
        char *tmp = (char*) realloc(*string, sizeof(char) * ((*size) + 1));
        if (tmp == NULL) {
            printR("Couldn't reallocate memory");
            return;
        }
        *string = tmp;
    }
    (*string)[*size] = newChar;
    (*size)++;
}

/***********************************************************************
 * @Name : addTextToString
 * @Def  : Appends a full string to a dynamically allocated string.
 * @Arg  : In  : string = pointer to string buffer
 *                additionalText = text to append
 *                size = starting size of the string
 * @Ret  : Returns the new string length
 ***********************************************************************/
int addTextToString(char **string, char *additionalText, int size) {
    int pos = 0;
    if(additionalText == NULL) return 0;
    
    int length = strlen(additionalText);

    while(pos < length) {
        addCharToString(string, &size, additionalText[pos]);
        pos++;
    }
    
    addCharToString(string, &size, '\0');
    return size-1;
}

/***********************************************************************
*
* @Name: readUpToChar
* @Def : Reads from a file descriptor one byte at a time until a given
*        delimiter is found or EOF is reached, storing bytes into a
*        dynamically allocated, null-terminated string.
* @Arg : In  : file       = file descriptor to read from
*              finalChar  = delimiter at which to stop reading
*        Out : string     = heap string filled with read bytes (without
*                           the delimiter). Caller must free.
*              stringSize = number of bytes written (excluding '\0')
* @Ret : Returns 0 if delimiter found, 1 on EOF reached before delimiter
*
***********************************************************************/
int readUpToChar(int file, char **string, char finalChar, int *stringSize) {
    int counter;
    char newChar;

    counter = read(file, &newChar, 1);
    if (counter < 0) {
        if (errno == EINTR) {
            return -1; 
        }
        readError();
    }
    
    while (counter > 0 && newChar != finalChar) {
        addCharToString(string, stringSize, newChar);
        counter = read(file, &newChar, 1);
        if (counter < 0) {
            if (errno == EINTR) {
                return -1; 
            }
            readError();
        }
    }

    if (*stringSize > 0 && (*string)[*stringSize - 1] == '\r') {
        (*stringSize)--;
    }

    addCharToString(string, stringSize, '\0');

    if (counter == 0) {
        return 1;
    } else {
        return 0;
    }
}

/***********************************************************************
*
* @Name: splitStringFromIndex
* @Def : Splits a string into whitespace-separated tokens starting from
*        a given index, returning a NULL-terminated array of heap strings.
* @Arg : In  : string   = input string to tokenize
*              nToSkip  = number of leading characters to skip
*        Out : nWords   = number of tokens returned
* @Ret : Array of char* with nWords entries (caller must free each word
*        and the array). Returns NULL on allocation failure.
*
***********************************************************************/
char **splitStringFromIndex(char *string, int nToSkip, int *nWords) {
    char **words = NULL;
    int i;
    int length = strlen(string);
    int inWord = 0;
    int size = 0;

    if (string == NULL) {
        return words;
    }

    *nWords = 0;

    for (i = nToSkip; i < length; i++) {
        if (string[i] != ' ' && string[i] != '&') {
            if (inWord == 0) {
                char **tmp = (char**) realloc(words, sizeof(char*) * ((*nWords) + 1));
                if (tmp == NULL) {
                    if (words != NULL) {
                        for (int k = 0; k < *nWords; k++) {
                            free(words[k]);
                        }
                        free(words);
                    }
                    return NULL;
                }
                words = tmp;
                words[*nWords] = NULL;
                size = 0;
                inWord = 1;
            }
            addCharToString(&words[*nWords], &size, string[i]);
        } else {
            if (inWord == 1) {
                addCharToString(&words[*nWords], &size, '\0');
                (*nWords)++;
                inWord = 0;
                size = 0;
            }
        }
    }

    if (inWord == 1) {
        addCharToString(&words[*nWords], &size, '\0');
        (*nWords)++;
        inWord = 0;
    }

    return words;
}

/***********************************************************************
 * @Name : stringToUpperCopy
 * @Def  : Creates an uppercase copy of a given string.
 * @Arg  : In  : str = input string
 * @Ret  : Returns a newly allocated uppercase string
 ***********************************************************************/
char *stringToUpperCopy(const char *str) {
    char *upper;
    int i;

    if (str == NULL) {
        return NULL;
    }

    upper = malloc(strlen(str) + 1);
    if (upper == NULL) {
        return NULL;
    }

    for (i = 0; str[i] != '\0'; i++) {
        upper[i] = (char)toupper((unsigned char)str[i]);
    }

    upper[i] = '\0';
    return upper;
}

/***********************************************************************
*
* @Name: realmExists
* @Def : Searches an array of MaesterRelations for a realm by name.
* @Arg : In  : maesters   = array of known realms
*              nMaesters  = number of realms in the array
*              nameToFind = realm name to look for 
*        Out : None
* @Ret : Returns the index of the matching realm on success; prints an
*        error and returns 0 if not found
*
***********************************************************************/
int realmExists(MaesterRelations *maesters, int nMaesters, char *nameToFind) {

    for (int i = 0; i < nMaesters; i++) {
        if (strcasecmp(maesters[i].connection.name, nameToFind) == 0) {
            return i;
        }
    }

    if (write(STDOUT_FILENO, "The realm described doesn't exist\n", strlen("The realm described doesn't exist\n")) < 0) {
        writeError();
    }
    return 0;
}

/***********************************************************************
 * @Name : getRealmPort
 * @Def  : Retrieves the port associated with a given realm name.
 * @Arg  : In  : name = realm name
 *                info = pointer to MaesterInfo structure
 * @Ret  : Returns the port number, or -1 if not found
 ***********************************************************************/
int getRealmPort(char *name, MaesterInfo *info) {

    for (int i = 0; i < info->maester.nMaesters; i++) {
        if (strcmp(info->maester.otherMaesters[i].connection.name, name) == 0){
            return info->maester.otherMaesters[i].connection.port;
        }
    }

    if (write(STDOUT_FILENO, "The realm couldn't be found\n", strlen("The realm couldn't be found\n")) < 0) {
        writeError();
    }
    return -1;
}

/***********************************************************************
*
* @Name: productisAvailable
* @Def : Checks whether a product exists and whether the requested
*        quantity is available in the local binary inventory list.
* @Arg : In  : products   = array of BinaryProduct entries
*              numProducts= number of products in the array
*              prodName   = product name to search (case-insensitive)
*              amount     = requested quantity
*        Out : None
* @Ret : Returns 1 if available, 0 if insufficient quantity, -1 if the
*        product does not exist (prints an explanatory message)
*
***********************************************************************/
int productisAvailable(BinaryProduct *products, int numProducts, char *prodName, int amount) {

    for (int i = 0; i < numProducts; i++) {

        if (strcasecmp(prodName, products[i].name) == 0) {
            if (products[i].amount >= amount) {
                return 1;
            } else {
                if (write(STDOUT_FILENO, "Amount of product requested exceeds amount of product owned\n", 60+strlen("\n")) < 0) {
                    writeError();
                }
                return 0;
            }
        }
    }

    if (write(STDOUT_FILENO, "Product doesn't exist\n", strlen("Product doesn't exist\n")) < 0) {
        writeError();
    }
    return -1;

}

/***********************************************************************
*
* @Name: checkMinWords
* @Def : Validates that a command has the minimum required number of
*        words/parameters and displays an error message if incomplete
* @Arg : In  : nWords = number of words in the command
*              string = error message to display if command is incomplete
*        Out : None
* @Ret : Returns 1 if command is incomplete, 0 if complete
*
***********************************************************************/
int checkMinWords(int nWords, char *string, int wantedWords) {
    char *buffer = NULL;

    // Check if command has minimum required parameters
    if (nWords < wantedWords) {
        asprintf(&buffer, "Incomplete command. %s\n", string);
        if (write(STDOUT_FILENO, buffer, strlen(buffer)) < 0) {
            writeError();
        }
        free(buffer);
        return 1;
    }
    return 0;
}

/***********************************************************************
 * @Name : getFileSize
 * @Def  : Determines the size of a file in bytes.
 * @Arg  : In  : path = file path
 * @Ret  : Returns file size in bytes, or 0 on error
 ***********************************************************************/
long getFileSize(char *path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return 0;
    } 
    long size = lseek(fd, 0, SEEK_END);
    close(fd);
    return size;
}

/***********************************************************************
*
* @Name: writeError
* @Def : Displays a standardized error message when a write operation
*        fails to inform the user of output issues
* @Arg : In  : None
*        Out : None
* @Ret : None (void function)
*
***********************************************************************/
void writeError() {
    write(STDOUT_FILENO, "There was an error writing to the output.\n", strlen("There was an error writing to the output.\n"));
}

/***********************************************************************
*
* @Name: readError
* @Def : Displays a standardized error message when a read operation
*        fails to inform the user of input issues
* @Arg : In  : None
*        Out : None
* @Ret : None (void function)
*
***********************************************************************/
void readError() {
    write(STDOUT_FILENO, "There was an error reading from the input.\n", strlen("There was an error reading from the input.\n"));
}

/***********************************************************************
 * @Name : printF
 * @Def  : Prints a formatted message to the terminal using synchronized
 *         access.
 * @Arg  : In  : buffer = message to print
 *                info = pointer to MaesterInfo structure
 ***********************************************************************/
void printF(char *buffer, MaesterInfo *info) {

    if (info == NULL) return;

    SEM_wait(&info->terminalMutex);
    if (write(STDOUT_FILENO, buffer, strlen(buffer))<0 && (errno != EINTR)) {
        writeError();
    }
    SEM_signal(&info->terminalMutex);

}

/***********************************************************************
 * @Name : makeConnectionCopy
 * @Def  : Copies connection information into an existing Connection
 *         structure, duplicating string fields.
 * @Arg  : In  : con = destination Connection
 *                toCopy = source Connection
 ***********************************************************************/
void makeConnectionCopy(Connection *con, Connection toCopy) {

    if (toCopy.name != NULL) {
        addTextToString(&con->name, toCopy.name, 0);
    }
    
    if (toCopy.ip != NULL) {
        addTextToString(&con->ip, toCopy.ip, 0);
    }
    
    (*con).port = toCopy.port;

}

/***********************************************************************
 * @Name : setNewAlliance
 * @Def  : Updates a MaesterRelations structure to mark an alliance and
 *         store new connection information.
 * @Arg  : In  : maester = pointer to MaesterRelations structure
 *                ip = IP address string
 *                port = port number
 ***********************************************************************/
void setNewAlliance(MaesterRelations *maester, char *ip, int port) {

    free(maester->connection.ip);
    maester->connection.ip = NULL;

    addTextToString(&maester->connection.ip, ip, 0);
    maester->connection.port = port;

    maester->isAlly = TRUE;
}

/***********************************************************************
 * @Name : printInventory
 * @Def  : Displays the contents of an inventory to the terminal.
 * @Arg  : In  : inventory = inventory to display
 *                info = pointer to MaesterInfo structure
 *                otherRealm = name of the other realm
 ***********************************************************************/
void printInventory(Inventory *inventory, MaesterInfo *info, char *otherRealm) {
    char *buffer;
    asprintf(&buffer, "\nListing products from %s:\n", otherRealm);
    printF(buffer, info);
    free(buffer);

    for (int i = 0; i < inventory->numProducts; i++) {
        char *buffer = NULL;
        asprintf(&buffer, "\t%d. %s (%d)\n", i + 1, inventory->products[i].name, inventory->products[i].amount);
        printF(buffer, info);
        free(buffer);
    }

    printF("\n$ ", info);
}   

/***********************************************************************
 * @Name : getRealmNameByIPPort
 * @Def  : Retrieves the realm name corresponding to an IP and port.
 * @Arg  : In  : ip = IP address
 *                port = port number
 *                maesterInfo = pointer to MaesterInfo structure
 * @Ret  : Returns the realm name, or "UNKNOWN" if not found
 ***********************************************************************/
char *getRealmNameByIPPort(char *ip, int port, MaesterInfo *maesterInfo) {

    if (maesterInfo->maester.myMaester.ip && strcmp(maesterInfo->maester.myMaester.ip, ip) == 0 && maesterInfo->maester.myMaester.port == port) {
        return maesterInfo->maester.myMaester.name;
    }

    for (int i = 0; i < maesterInfo->maester.nMaesters; i++) {
        Connection connection = maesterInfo->maester.otherMaesters[i].connection;
        if (connection.ip && strcmp(connection.ip, ip) == 0 && connection.port == port && strcmp(connection.name, "DEFAULT") != 0) {
            return connection.name;
        }
    }

    return "UNKNOWN";
}

/***********************************************************************
 * @Name : realmPosByRoute
 * @Def  : Determines the position index of a realm based on its route.
 * @Arg  : In  : ip = IP address
 *                port = port number
 *                maesterInfo = pointer to MaesterInfo structure
 * @Ret  : Returns the realm index, or -1 if not found
 ***********************************************************************/
int realmPosByRoute(char *ip, int port, MaesterInfo *maesterInfo) {

    if (maesterInfo->maester.myMaester.ip && strcmp(maesterInfo->maester.myMaester.ip, ip) == 0 && maesterInfo->maester.myMaester.port == port) {
        return -1;
    }

    for (int i = 1; i < maesterInfo->maester.nMaesters; i++) {
        Connection connection = maesterInfo->maester.otherMaesters[i].connection;
        if (connection.ip && strcmp(connection.ip, ip) == 0 && connection.port == port && strcmp(connection.name, "DEFAULT") != 0) {
            return i;
        }
    }

    return -1;
}

/***********************************************************************
 * @Name : modifyPledge
 * @Def  : Updates or inserts a pledge entry for a given realm.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                posMaester = position index of the maester
 *                status = new pledge status
 ***********************************************************************/
void modifyPledge(MaesterInfo *info, int posMaester, int status) {
    int found = 0;
    char *realmName = info->maester.otherMaesters[posMaester].connection.name;

    for (int i = 0; i < info->maester.nPledges; i++) {
        if (strcmp(info->maester.pledges[i].realmName, realmName) == 0) {
            if (info->maester.pledges[i].status == PLEDGE_PENDING || info->maester.pledges[i].status == PLEDGE_WAITING_FOR_RESPONSE) {
                info->maester.pledges[i].status = status;
                found = 1;
                break;
            }
        }
    }

    if (!found) {
        Pledge *tmp = realloc(info->maester.pledges, sizeof(Pledge) * (info->maester.nPledges + 1));
        if (!tmp) {
            return;
        }
        info->maester.pledges = tmp;

        info->maester.pledges[info->maester.nPledges].realmName = NULL;
        addTextToString(&info->maester.pledges[info->maester.nPledges].realmName, realmName, 0);
        info->maester.pledges[info->maester.nPledges].status = status;
        info->maester.nPledges += 1;
    }
}

/***********************************************************************
 * @Name : constructSemaphores
 * @Def  : Constructs named semaphores for terminal and inventory access.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                terminalKey = key for terminal semaphore
 *                inventoryKey = key for inventory semaphore
 * @Ret  : Returns 0 on success, -1 on error
 ***********************************************************************/
int constructSemaphores(MaesterInfo *info, key_t terminalKey, key_t inventoryKey) {
    if (SEM_constructor_with_name(&info->terminalMutex, terminalKey) < 0) {
        printR("Error creating terminal semaphore\n");
        return -1;
    }

    if (SEM_constructor_with_name(&info->inventoryMutex, inventoryKey) < 0) {
        printR("Error creating inventory semaphore\n");
        return -1;
    }

    return 0;
}