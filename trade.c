/***********************************************************************
*
* @File    : trade.c
* @Purpose : Handles trade operations including product management and
*            trade order processing between realms
* @Author  : Èlia Clavaguera and Alex Verdú
* @Date    : 26/10/2025
*
***********************************************************************/

#include "trade.h"


/***********************************************************************
*
* @Name: getProductName
* @Def : Builds a single product name from words[1..nWords-2] (last word
*        is assumed to be the amount, and first the command)
* @Arg : In  : words  = array of words
*              nWords = number of words
*        Out : None
* @Ret : Dynamic string with the name, or NULL
*
***********************************************************************/
char *getProductName(char **words, int nWords) {
    //start string with just null character to be able to edit it
    char *prodName = malloc(1);
    if (!prodName) return NULL;
    prodName[0] = '\0';

    //we skip the first and last words
    for (int i = 1; i < nWords-1; i++) {

        //calculate new length and realloc memory
        int newLen = strlen(prodName) + strlen(words[i]) + 2;
        char *tmp = realloc(prodName, newLen);
        if (!tmp) {
            free(prodName);
            return NULL;
        }
        prodName = tmp;

        //add space between words
        if (strlen(prodName) > 0) strcat(prodName, " ");
        strcat(prodName, words[i]);

    }

    return prodName;
}

/***********************************************************************
*
* @Name: addProduct
* @Def : Adds a product to the trade inventory or increases its amount
*        if it already exists in the list
* @Arg : In  : product = name of the product to add
*              amount = quantity of the product to add
*              tradeInventory = pointer to TradeList structure to modify
*        Out : tradeInventory = updated with new or modified product
* @Ret : None (void function)
*
***********************************************************************/
void addProduct(char *product, int amount, Inventory *tradeInventory, float weight) {
    int found = 0;

    // Check if product already exists in trade inventory
    for (int i = 0; i < tradeInventory->numProducts; i++) {
        if (strcasecmp(product, tradeInventory->products[i].name) == 0) {
            tradeInventory->products[i].amount += amount;
            found = 1;
            return;
        }
    }
    
    // Add new product if not found
    if (!found) {
        if (tradeInventory->numProducts == 0) {
            tradeInventory->products = (BinaryProduct*) malloc (sizeof(BinaryProduct));
        } else {
            BinaryProduct *tmp = realloc(tradeInventory->products, sizeof(BinaryProduct)*(tradeInventory->numProducts+1));
            if (tmp != NULL) {
                tradeInventory->products = tmp;
            }
        }
        
        strcpy(tradeInventory->products[tradeInventory->numProducts].name, product);
        tradeInventory->products[tradeInventory->numProducts].amount = amount;
        tradeInventory->products[tradeInventory->numProducts].weight = weight;
        tradeInventory->numProducts++;
    }

}

/***********************************************************************
*
* @Name: removeProduct
* @Def : Removes a specified amount of a product from the trade
*        inventory, or removes the product entirely if amount reaches 0
* @Arg : In  : product = name of the product to remove
*              amount = quantity of the product to remove
*              tradeInventory = pointer to TradeList structure to modify
*        Out : tradeInventory = updated with reduced or removed product
* @Ret : None (void function)
*
***********************************************************************/
void removeProduct(char *product, int amount, Inventory *tradeInventory) {
    int found = 0;

    // Search for product in trade inventory
    for (int i = 0; i < tradeInventory->numProducts; i++) {
        if (strcasecmp(product, tradeInventory->products[i].name) == 0) {
            tradeInventory->products[i].amount -= amount;

            // Remove product completely if amount reaches or goes below 0
            if (tradeInventory->products[i].amount <= 0) {
                // Remove product from trade inventory;
                // From the product to remove to the last product, shift left
                for (int j = i; j < tradeInventory->numProducts - 1; j++) {
                    tradeInventory->products[j] = tradeInventory->products[j + 1];
                }
                tradeInventory->numProducts--;
                // Resize the products array
                // If no products left, free the array
                if (tradeInventory->numProducts == 0) {
                    free(tradeInventory->products);
                    tradeInventory->products = NULL;
                } else {
                    BinaryProduct *tmp = realloc(tradeInventory->products, sizeof(BinaryProduct) * (tradeInventory->numProducts));
                    if (tmp != NULL) {
                        tradeInventory->products = tmp;
                    }
                }
            }
            found = 1;
            return;
        }
    }

    if (!found) {
        if (write(STDOUT_FILENO, "Product not found in trade inventory\n", strlen("Product not found in trade inventory\n")) < 0) {
            writeError();
        }
    }
}

/***********************************************************************
*
* @Name: sendTradeOrder
* @Def : Writes the trade inventory to a file and sends a trade order
*        to the specified realm
* @Arg : In  : tradeInventory = pointer to TradeList with products to send
*              reciever = Connection information of receiving realm
*              maesterPath = path identifier of the sending Maester
*        Out : None
* @Ret : None (void function)
*
***********************************************************************/
void sendTradeOrder(Inventory *tradeInventory, Connection reciever, char *maesterPath, MaesterInfo *info, char *originalCommand) {
    char *buffer = NULL;

    if (tradeInventory->numProducts == 0) {
        if (write(STDOUT_FILENO, "No products in trade inventory to send.\n", strlen("No products in trade inventory to send.\n")) < 0) {
            writeError();
        }
        return;
    }

    char *recieverNameLower = NULL;
    asprintf(&recieverNameLower, "%s", reciever.name);
    for (int i = 0; recieverNameLower[i]; i++) {
        recieverNameLower[i] = tolower(recieverNameLower[i]);
    }
    asprintf(&buffer, "data%s/%s_trade_order.txt", maesterPath, recieverNameLower);

    free(recieverNameLower);
    recieverNameLower = NULL;
    if (writeTradingListFile(tradeInventory, buffer) == -1) {
        writeError();
        free(buffer);
        buffer = NULL;
        return;
    } else {
        free(buffer);
        buffer = NULL;
        initiateMission(originalCommand, info);
    }
}

/***********************************************************************
 * @Name : getProductWeight
 * @Def  : Retrieves the weight of a product from the inventory.
 * @Arg  : In  : products = array of available products
 *                numProducts = number of products
 *                prodName = product name
 * @Ret  : Returns the product weight, or 0.0 if not found
 ***********************************************************************/
float getProductWeight(BinaryProduct *products, int numProducts, char *prodName) {
    for (int i = 0; i < numProducts; i++) {
        if (strcasecmp(products[i].name, prodName) == 0) {
            return products[i].weight;
        }
    }
    return 0.0;
}

/***********************************************************************
 * @Name : tradeCommand
 * @Def  : Parses and executes trade-related subcommands such as add,
 *         remove, send, and cancel.
 * @Arg  : In  : command = user input command
 *                inventory = local inventory
 *                reciever = destination realm connection
 *                tradeInventory = trade inventory structure
 *                maesterPath = local maester path identifier
 *                info = pointer to MaesterInfo structure
 *                originalCommand = original user command
 ***********************************************************************/
void tradeCommand(char *command, Inventory *inventory, Connection reciever, Inventory *tradeInventory, char *maesterPath, MaesterInfo *info, char *originalCommand) {
    char **words = NULL;
    int nWords = 0;
    char *buffer = NULL;
    char *prodName = NULL;

    // Split command into individual words for parsing
    words = splitStringFromIndex(command, 0, &nWords);

    if (words != NULL && nWords > 0) {
        if (strcasecmp(words[0], "add") == 0 ) {

            if (checkMinWords(nWords, "Did you mean to say add <product> <amount>", 3) == 0) {
                // If the last word is not a number
                if (atoi(words[nWords - 1]) == 0) { 
                    write(STDOUT_FILENO, "The last parameter must be a valid number greater than 0.\n", strlen("The last parameter must be a valid number greater than 0.\n"));
                } else {
                    prodName = getProductName(words, nWords);
                    if (prodName != NULL) {
                        if (productisAvailable(inventory->products, inventory->numProducts, prodName, atoi(words[nWords-1])) == 1) {
                            float weight = getProductWeight(inventory->products, inventory->numProducts, prodName);
                            addProduct(prodName, atoi(words[nWords-1]), tradeInventory, weight);
                        }
                    }
                }
            }

        } else if (strcasecmp(words[0], "remove") == 0) {

            if (checkMinWords(nWords, "Did you mean to say remove <product> <amount>", 3) == 0) {
                // If the last word is not a number
                if (atoi(words[nWords - 1]) == 0) { 
                    write(STDOUT_FILENO, "The last parameter must be a valid number sgreater than 0.\n", strlen("The last parameter must be a valid number greater than 0.\n"));
                } else {
                    prodName = getProductName(words, nWords);
                    if (prodName != NULL) {
                        removeProduct(prodName, atoi(words[nWords-1]), tradeInventory);
                    }
                }
            }

        } else if (strcasecmp(words[0], "send") == 0) {
            if (nWords == 1) {
                sendTradeOrder(tradeInventory, reciever, maesterPath, info, originalCommand);
            } else {
                write(STDOUT_FILENO, "SEND command does not require additional parameters.\n", strlen("SEND command does not require additional parameters.\n"));
            }
        } else if (strcasecmp(words[0], "cancel") == 0) {
            if (nWords == 1) {
                write(STDOUT_FILENO, "Cancelled order\n", strlen("Cancelled order\n"));
            } else {
                write(STDOUT_FILENO, "CANCEL command does not require additional parameters.\n", strlen("CANCEL command does not require additional parameters.\n"));
            }
        } else {
            if (write(STDOUT_FILENO, "Unknown command\n", strlen("Unknown command\n")) < 0) {
                writeError();
            }
        }
    }

    //free used memory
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

    if (prodName != NULL) {
        free(prodName);
        prodName = NULL;
    }

}

/***********************************************************************
 * @Name : writeWelcomeMessage
 * @Def  : Displays an introductory message when entering trade mode,
 *         listing available products.
 * @Arg  : In  : inventory = local inventory
 *                reciever = destination realm connection
 ***********************************************************************/
void writeWelcomeMessage(Inventory *inventory, Connection reciever) {
    char *buffer = NULL;

    asprintf(&buffer, "Entering trade mode with %s.\nAvailable products: ", reciever.name);
    if (write(STDOUT_FILENO, buffer, strlen(buffer)) < 0) {
        writeError();
    }
    free(buffer);
    buffer=NULL;

    for (int i = 0; i < inventory->numProducts; i++) {
        if (i != 0) {
            if (write(STDOUT_FILENO, ", ", 2) < 0) {
                writeError();
            }
        }
        asprintf(&buffer, "%s", inventory->products[i].name);
        if (write(STDOUT_FILENO, buffer, strlen(buffer)) < 0) {
            writeError();
        }
        free(buffer);
        buffer=NULL;
    }

    if (write(STDOUT_FILENO, ".\n", strlen(".\n")) < 0) {
        writeError();
    }
}

/***********************************************************************
 * @Name : startTradeMenu
 * @Def  : Launches the interactive trade menu and processes user input
 *         until the trade is completed or cancelled.
 * @Arg  : In  : inventory = local inventory
 *                reciever = destination realm connection
 *                maesterPath = local maester path identifier
 *                exit = pointer to global exit flag
 *                info = pointer to MaesterInfo structure
 *                originalCommand = original user command
 ***********************************************************************/
void startTradeMenu(Inventory *inventory, Connection reciever, char *maesterPath, int *exit, MaesterInfo *info, char *originalCommand) {
    char *input = NULL;
    int size = 0;
    char *buffer = NULL;
    Inventory tradeInventory;

    tradeInventory.products = NULL;
    tradeInventory.numProducts = 0;

    writeWelcomeMessage(inventory, reciever);

    do {
        if (input != NULL) {
            free(input);
            input = NULL;
        }
        size = 0;

        if (write(STDOUT_FILENO, "(trade)> ", 9) < 0) {
            writeError();
        }
        int readResult = readUpToChar(STDIN_FILENO, &input, '\n', &size);
        if (readResult < 0) {
            break;
        }
        tradeCommand(input, inventory, reciever, &tradeInventory, maesterPath, info, originalCommand);

    } while (strcasecmp(input, "cancel") != 0 && strcasecmp(input, "send") != 0 && !*exit);

    if (input != NULL) {
        free(input);
        input = NULL;
    }

    if (buffer != NULL) {
        free(buffer);
        buffer = NULL;
    }

    free(tradeInventory.products);
}

/***********************************************************************
 * @Name : checkTradePossible
 * @Def  : Verifies whether the requested trade can be fulfilled using
 *         the local inventory.
 * @Arg  : In  : tradeInventory = requested trade inventory
 *                inventory = local inventory
 * @Ret  : Returns 0 if trade is possible, -1 otherwise
 ***********************************************************************/
int checkTradePossible(Inventory *tradeInventory, Inventory *inventory) {
    for (int i = 0; i < tradeInventory->numProducts; i++) {
        int found = 0;
        for (int j = 0; j < inventory->numProducts; j++) {
            if (strcasecmp(tradeInventory->products[i].name, inventory->products[j].name) == 0) {
                found = 1;
                if (tradeInventory->products[i].amount > inventory->products[j].amount) {
                    return -1; // Not enough quantity available
                }
                break;
            }
        }
        if (!found) {
            return -1; // Product not found in inventory
        }
    }
    return 0; // Trade possible
}