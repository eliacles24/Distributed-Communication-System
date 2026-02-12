/***********************************************************************
*
* @File    : fileHandler.c
* @Purpose : Handles file operations for reading and writing inventory
*            and configuration data.
* @Author  : Èlia Clavaguera and Alex Verdú
* @Date    : 26/10/2025
*
***********************************************************************/

#include "fileHandler.h"

/***********************************************************************
* @Name: readInventoryFile
* @Def : Reads a binary inventory file and loads all products into
*        memory, dynamically allocating space for each product entry
* @Arg : In  : filename = path to the binary inventory file
*        Out : None
* @Ret : Returns Inventory structure containing all loaded products,
*        or empty inventory on error
***********************************************************************/
Inventory readInventoryFile(char *filename) {
    int fd;
    BinaryProduct tempProduct;
    Inventory inventory;

    inventory.numProducts = 0;
    inventory.products = NULL;

    fd = open(filename, O_RDONLY);

    if (fd == -1) {
        if (write(STDOUT_FILENO, "Error, could not open file.\n", 28) < 0) {
            writeError();
        }
        return inventory;

    } else{

        while (read(fd, &tempProduct, sizeof(tempProduct)) > 0) {
            // Increase product array size and add new product
            BinaryProduct *tmp = (BinaryProduct *) realloc(inventory.products, sizeof(BinaryProduct) * (inventory.numProducts + 1));
            if (tmp == NULL) {
                if (write(STDOUT_FILENO, "Error, could not realloc memory.\n", 33) < 0) {
                    writeError();
                }
                close(fd);
                inventory.products = NULL;
                return inventory;
            }
            inventory.products = tmp;
            inventory.products[inventory.numProducts] = tempProduct;
            inventory.numProducts++;
        }
    }

    close(fd);
    return inventory;
}

/***********************************************************************
 * @Name : capitalizeProductName
 * @Def  : Normalizes a product name by lowercasing all characters and
 *         capitalizing the first letter of each word.
 * @Arg  : In  : name = product name string to modify
 ***********************************************************************/
void capitalizeProductName(char *name) {
    // First, we convert the entire name to lowercase
    for (int i = 0; name[i]; i++) {
        name[i] = tolower(name[i]);
    }
    // Then, we capitalize the first letter of each word
    int len = strlen(name);
    for (int i=0; i<len && name[i] != '\0'; i++) {
        if (i == 0 || name[i-1] == ' ') {
            name[i] = toupper(name[i]);
        }
    }
}

/***********************************************************************
 * @Name : writeInventoryFile
 * @Def  : Writes the contents of an inventory structure to a binary
 *         file, overwriting any existing data.
 * @Arg  : In  : inventory = inventory structure to write
 *                filename = destination file path
 ***********************************************************************/
void writeInventoryFile(Inventory *inventory, char *filename) {
    int fd;

    fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0600);

    if (fd == -1) {
        printR("Error, could not open inventory file to write.\n");
        return;
    }

    for (int i = 0; i < inventory->numProducts; i++) {
        if (inventory->products[i].amount > 0) {
            // Format product names to capitalize all first letters
            capitalizeProductName(inventory->products[i].name);
            if (write(fd, &inventory->products[i], sizeof(BinaryProduct)) == -1) {
                printR("Error, could not write to inventory file.\n");
                close(fd);
                return;
            }
        }
    }

    close(fd);
}

/***********************************************************************
*
* @Name: addRealmRoute
* @Def : Adds a new realm route entry to the configuration structure,
*        allocating memory for a new MaesterRelations element and
*        initializing its connection details. Dynamic memory
* @Arg : In  : config   = pointer to Maester structure to modify
*              provName = name of the new realm to add
*        Out : config updated with a new realm route
* @Ret : None
*
***********************************************************************/
void addRealmRoute(Maester *config, char *provName) {

    if ((*config).otherMaesters == NULL) {
        (*config).otherMaesters = (MaesterRelations*) malloc (sizeof(MaesterRelations));
    } else {
        MaesterRelations *tmp = realloc((*config).otherMaesters, sizeof(MaesterRelations)*((*config).nMaesters+1));
        if (tmp != NULL) {
            (*config).otherMaesters = tmp;
        }
    }

    (*config).otherMaesters[(*config).nMaesters].connection.name = (char *) malloc (sizeof(char)*(strlen(provName)+1));
    strcpy((*config).otherMaesters[(*config).nMaesters].connection.name, provName);

    (*config).otherMaesters[(*config).nMaesters].connection.ip = NULL;
    (*config).otherMaesters[(*config).nMaesters].connection.port = 0;
    (*config).otherMaesters[(*config).nMaesters].isAlly = 0;    
    (*config).otherMaesters[(*config).nMaesters].isConnected = 1;

    (*config).nMaesters++;

}

/***********************************************************************
*
* @Name: readConfigFile
* @Def : Reads and parses a configuration file defining the current
*        Maester’s realm, network settings, number of envoys, and known
*        realm routes. Dynamically allocates memory for all fields.
* @Arg : In  : filename = path to the configuration file
*        Out : None
* @Ret : Maester structure fully initialized with configuration data,
*        or empty structure on error
*
***********************************************************************/
void readConfigFile(char *filename, Maester *config) {
    int fd, size = 0, counter, i = 0;
    char *buffer = NULL;

    fd = open(filename, O_RDONLY, 0600);

    if (fd == -1) {

        if (asprintf(&buffer, "File %s couldn't be opened!\n", filename) != -1) {
            if (write(STDOUT_FILENO, buffer, strlen(buffer)) < 0) {
                exit(EXIT_FAILURE);
            }
        }

        free(buffer);
        buffer = NULL;

    } else {

        //name of realm
        counter = readUpToChar(fd, &config->myMaester.name, '\n', &size);
        size = 0;

        //path
        counter = readUpToChar(fd, &config->path, '\n', &size);
        size = 0;

        //num of envoys
        counter = readUpToChar(fd, &buffer, '\n', &size);
        config->numEnvoys = atoi(buffer);
        free(buffer);
        buffer = NULL;
        size = 0;

        //IP and Port for Maester
        counter = readUpToChar(fd, &config->myMaester.ip, '\n', &size);
        size = 0;

        counter = readUpToChar(fd, &buffer, '\n', &size);
        config->myMaester.port = atoi(buffer);
        free(buffer);
        buffer = NULL;
        size = 0;

        //Routes
        counter = readUpToChar(fd, &buffer, '\n', &size);
        free(buffer);
        buffer = NULL;
        size = 0;

        if (counter == 0) {
            //reading name
            counter = readUpToChar(fd, &buffer, ' ', &size);
            size = 0;

            while(counter == 0) {

                //creating space for new route and adding name
                addRealmRoute(config, buffer);
                free(buffer);
                buffer = NULL;

                //adding ip
                counter = readUpToChar(fd, &config->otherMaesters[config->nMaesters-1].connection.ip, ' ', &size);
                size = 0;

                //adding port
                counter = readUpToChar(fd, &buffer, '\n', &size);
                config->otherMaesters[config->nMaesters-1].connection.port = atoi(buffer);
                free(buffer);
                buffer = NULL;
                size = 0;

                //restarting loop by trying to read name
                counter = readUpToChar(fd, &buffer, ' ', &size);
                size = 0;
                i++;

            }

        }

        if (buffer != NULL) {
            free(buffer);
            buffer = NULL;
        }

        close(fd);
    }

}

/***********************************************************************
*
* @Name: writeTradingListFile
* @Def : Writes a trade inventory list to a text file containing
*        product names and amounts for trade orders
* @Arg : In  : tradeInventory = pointer to TradeList structure with
*                                products to write
*              filename = path to the text file to create
*              receiverName = name of the realm receiving the trade
*        Out : None
* @Ret : Returns 0 on success, -1 on error
*
***********************************************************************/
int writeTradingListFile(Inventory *tradeInventory, char *filename) {
    int fd;
    char *buffer = NULL;

    fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0600);

    if (fd == -1) {
        printR("Error, could not open trading list file.\n");
        return -1;
    }

    for (int i = 0; i < tradeInventory->numProducts; i++) {
        asprintf(&buffer, "%s\n", tradeInventory->products[i].name);
        if (write(fd, buffer, strlen(buffer)) < 0) {
            writeError();
        }
        free(buffer);
        buffer = NULL;

        asprintf(&buffer, "%d\n", tradeInventory->products[i].amount);
        if (write(fd, buffer, strlen(buffer)) < 0) {
            writeError();
        }
        free(buffer);
        buffer = NULL;

        asprintf(&buffer, "%f\n", tradeInventory->products[i].weight);
        if (write(fd, buffer, strlen(buffer)) < 0) {
            writeError();
        }
        free(buffer);
        buffer = NULL;
    }

    close(fd);
    return 0;
}

/***********************************************************************
 * @Name : getFileData
 * @Def  : Reads a fixed-size data block from a file based on the
 *         current transfer offset.
 * @Arg  : In  : filename = name of the file to read
 *                lastPartRead = index of the last block read
 *                info = pointer to MaesterInfo structure
 *         Out : data = buffer where data is stored
 *                bytesReadOut = number of bytes read
 * @Ret  : Returns 0 to continue, 1 on end of file, -1 on error
 ***********************************************************************/
int getFileData(char *filename, int *lastPartRead, MaesterInfo *info, uint8_t data[275], int *bytesReadOut) {

    // Convert filename to lower case
    char *lowerFilename = NULL;
    asprintf(&lowerFilename, "%s", filename);
    int len = strlen(lowerFilename);
    for (int i=0; i < len; i++) {
        lowerFilename[i] = tolower(lowerFilename[i]);
    }

    char *fullPath = NULL;
    asprintf(&fullPath, "data%s/%s", info->maester.path, lowerFilename);

    free(lowerFilename);

    int fd = open(fullPath, O_RDONLY);

    if (fd == -1) {
        char *buf = NULL;
        asprintf(&buf, "Error opening file %s\n", fullPath);
        printF(buf, info);
        free(buf);
        free(fullPath);
        return -1;
    }

    free(fullPath);


    off_t fileOffset = (off_t)(*lastPartRead) * 275;
    if (lseek(fd, fileOffset, SEEK_SET) == (off_t)-1) {
        printF("Error moving file pointer\n", info);
        close(fd);
        return -1;
    }

    int n = read(fd, data, 275);
    if (n == -1) {
        printF("Error reading file\n", info);
        close(fd);
        return -1;
    }

    close(fd);

    if (n == 0) {
        *bytesReadOut = 0;
        return 1; 
    }

    *bytesReadOut = n;
    (*lastPartRead)++;

    if (n < 275) {
        return 1;
    }

    return 0;
}

/***********************************************************************
 * @Name : appendDataToFile
 * @Def  : Appends received data to a destination file during a
 *         transfer operation.
 * @Arg  : In  : path = destination file path
 *                data = data buffer to append
 *                dataLength = number of bytes to write
 *                info = pointer to MaesterInfo structure
 * @Ret  : Returns 0 on success, -1 on error
 ***********************************************************************/
int appendDataToFile(char *path, uint8_t *data, int dataLength, MaesterInfo *info) {
    
    // Convert path to lower case
    char *lowerPath = NULL;
    asprintf(&lowerPath, "%s", path);
    int len = strlen(lowerPath);
    for (int i=0; i < len; i++) {
        lowerPath[i] = tolower(lowerPath[i]);
    }

    char *fullPath = NULL;
    asprintf(&fullPath, "data%s/%s", info->maester.path, lowerPath);

    free(lowerPath);

    int fd = open(fullPath, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd == -1) {
        free(fullPath);
        return -1;
        printF("Error opening destination file for writing\n", info);
        return -1;
    }
    free(fullPath);

    int result = write(fd, data, dataLength);
    close(fd);

    if (result == -1) {
        printF("Error writing to destination file\n", info);
        return -1;
    }

    if (result != dataLength) { // Not all data was written
        return -1;
    }

    return 0;
}

/***********************************************************************
 * @Name : readTradeListFile
 * @Def  : Reads a trade list file and loads its contents into an
 *         inventory structure.
 * @Arg  : In  : filename = path to the trade list file
 *                info = pointer to MaesterInfo structure
 * @Ret  : Returns an Inventory structure with the trade products
 ***********************************************************************/
Inventory readTradeListFile(char *filename, MaesterInfo *info) {
    Inventory tradeList;
    tradeList.products = NULL;
    tradeList.numProducts = 0;

    int fd = open(filename, O_RDONLY);
    if (fd == -1) {
        printF("Error opening trade list file\n", info);
        return tradeList;
    }

    char *line1 = NULL, *line2 = NULL, *line3 = NULL;
    int cap1 = 0, cap2 = 0, cap3 = 0;

    while (1) {
        int resultLine1 = readUpToChar(fd, &line1, '\n', &cap1);
        if (resultLine1 != 0) {
            if (line1 != NULL) {
                free(line1);
                line1 = NULL;
            }
            break;
        }

        if (line1 == NULL) {
            break;
        }

        int resultLine2 = readUpToChar(fd, &line2, '\n', &cap2);
        if (resultLine2 != 0 || line2 == NULL) {
            free(line1); 
            line1 = NULL;
            if (line2) { 
                free(line2); 
                line2 = NULL; 
            }
            break;
        }

        int resultLine3 = readUpToChar(fd, &line3, '\n', &cap3);
        if (resultLine3 != 0 || line3 == NULL) {
            free(line1);
            free(line2);
            line1 = line2 = NULL;
            if (line3) { 
                free(line3); 
                line3 = NULL; 
            }
            break;
        }

        BinaryProduct *tmp = realloc(tradeList.products, sizeof(BinaryProduct) * (tradeList.numProducts + 1));
        if (tmp == NULL) {
            printF("Error reallocating memory for trade list\n", info);
            free(line1); free(line2); free(line3);
            line1 = line2 = line3 = NULL;
            break;
        }
        tradeList.products = tmp;

        memset(tradeList.products[tradeList.numProducts].name, 0, sizeof(tradeList.products[tradeList.numProducts].name));
        strncpy(tradeList.products[tradeList.numProducts].name, line1, sizeof(tradeList.products[tradeList.numProducts].name) - 1);

        tradeList.products[tradeList.numProducts].amount = atoi(line2);
        tradeList.products[tradeList.numProducts].weight = (float)atof(line3);
        tradeList.numProducts++;

        free(line1); 
        free(line2); 
        free(line3);
        line1 = line2 = line3 = NULL;
        cap1 = cap2 = cap3 = 0;
    }

    close(fd);
    return tradeList;
}

/***********************************************************************
 * @Name : prepareDestinationFile
 * @Def  : Creates or truncates a destination file before starting a
 *         data transfer.
 * @Arg  : In  : path = destination file path
 *                info = pointer to MaesterInfo structure
 * @Ret  : Returns 0 on success, -1 on error
 ***********************************************************************/
int prepareDestinationFile(char *path, MaesterInfo *info) {
    // Convert path to lower case
    char *lowerPath = NULL;
    asprintf(&lowerPath, "%s", path);
    int len = strlen(lowerPath);
    for (int i=0; i < len; i++) {
        lowerPath[i] = tolower(lowerPath[i]);
    }

    char *fullPath = NULL;
    asprintf(&fullPath, "data%s/%s", info->maester.path, lowerPath);

    free(lowerPath);
    
    int fd = open(fullPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    
    if (fd == -1) {
        char *buf = NULL;
        asprintf(&buf, "Error preparing destination file %s\n", fullPath);
        printF(buf, info);
        free(buf);
        free(fullPath);
        return -1;
    }
    free(fullPath);
    close(fd);
    return 0;
}

/***********************************************************************
 * @Name : fileExists
 * @Def  : Checks whether a file exists within the Maester data path.
 * @Arg  : In  : fileName = name of the file to check
 *                info = pointer to MaesterInfo structure
 * @Ret  : Returns 1 if the file exists, 0 otherwise
 ***********************************************************************/
int fileExists(char *fileName, MaesterInfo *info) {
    // Convert fileName to lower case
    char *lowerFileName = NULL;
    asprintf(&lowerFileName, "%s", fileName);
    int len = strlen(lowerFileName);
    for (int i=0; i < len; i++) {
        lowerFileName[i] = tolower(lowerFileName[i]);
    }

    char *fullPath = NULL;
    asprintf(&fullPath, "data%s/%s", info->maester.path, lowerFileName);
    free(lowerFileName);
    int fd = open(fullPath, O_RDONLY);
    free(fullPath);
    if (fd == -1) {
        return 0;
    }
    close(fd);
    return 1;
}

/***********************************************************************
 * @Name : getMD5Sum
 * @Def  : Computes the MD5 checksum of a file by invoking the system
 *         md5sum command and capturing its output.
 * @Arg  : In  : path = path of the file to hash
 *                md5Out = pointer to store the resulting checksum
 *                info = MaesterInfo structure
 ***********************************************************************/
void getMD5Sum(char *path, char **md5Out, MaesterInfo info) {
    int fd[2];
    int pid;
    int size = 0;        

    *md5Out = NULL; 

    if (pipe(fd) == ERROR) {
        printR("Error creating pipe md5sum\n");
        return;
    }

    pid = fork();
    
    switch (pid) {
        case -1:  
            close(fd[PIPE_READ]);
            close(fd[PIPE_WRITE]);
            printR("Error forking md5sum\n");
            break;

        case 0:    // CHILD
            close(fd[PIPE_READ]);
            dup2(fd[PIPE_WRITE], STDOUT_FILENO);      
            close(fd[PIPE_WRITE]);

            char *pathCopy = NULL;
            asprintf(&pathCopy, "%s", path);
            int len = strlen(pathCopy);
            for (int i=0; i < len; i++) {
                pathCopy[i] = tolower(pathCopy[i]);
            }                

            char *args[] = { "md5sum", pathCopy, NULL };
            closeResources(&info);
            execvp("md5sum", args);
            _exit(1);
            break;

        default:   // PARENT
            close(fd[PIPE_WRITE]);
            
            int ret;
            do {
                ret = readUpToChar(fd[0], md5Out, ' ', &size);
            } while (ret == -1 && errno == EINTR);
            
            close(fd[PIPE_READ]);
            waitpid(pid, NULL, 0);
            break;
    }
}