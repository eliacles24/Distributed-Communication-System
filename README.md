# The Citadel System

The Citadel System is a multi-process world where each Maester
represents a Great House. Realms communicate using multi-hop routing, alliances,
and trading mechanics.

This project is part of the Operating Systems course (25/26)

## Table of Contents
- Overview
- Latest Version
- Installation & Build
- Running the Program
- User Commands
- Project Structure
- Authors

## Overview
The Citadel System simulates a network of Maesters where each instance:

- Loads its realm configuration (.dat)
- Loads inventory (.db)
- Communicates using a fixed 320-byte protocol
- Routes messages through intermediate kingdoms
- Forms alliances
- Initiates basic trades

Communication mimics raven travel: hops between nodes until reaching the destination.

## Latest Version

Implemented:
- Realm configuration loading
- Product inventory loading
- Fully interactive command terminal
- Multi-hop routing
- Alliance request/response
- Basic trade submenu
- Frame checksum handling
- Default routing logic
- Sigil file transfers
- Product list binary transfers
- Order transfers
- Stock updates
- Envoy processes to allow for simultaneous missions

## Installation & Build
### Option 1 — Using a .tar
```bash
#Decompress the project tar
tar -xvf project.tar

#Build the project using the makefile
make
```

### Option 2 — Cloning the repository
```bash
#Clone the repository from github
git clone https://github.com/alexverdu1/SO.git

#Enter the project directory
cd ph4

#Build the project using the makefile
make
```
For both options you may use make clean before compiling the project to remove any preexisting executable or binary files.

## Running the Program
```bash
#The data folder allows to simulate an environment equal to the one proposed in the global testing instructions, to run it follow these steps:
./program thevale.dat thevale_stock.db # In matagalls (Realm A)

./program kingslanding.dat kingslanding_stock.db # In montserrat (Realm B)
./program targaryen.dat targaryen_stock.db # In montserrat (Realm C)

./program stark.dat stark_stock.db # In puigpedros (Realm D)
./program dragonstone.dat dragonstone_stock.db # In puigpedros (Realm E)
```

The program allows for more maester processes. To be able to run them, their configuration (.dat) files must be added to the data/ folder.
Then a new folder must be created inside the data/ folder with the path in the configuration file for that realm. In that folder, the sigil file and stock files must be placed.
Lastly, the ip for those extra processes must be one of the three server's ip and then port must be different from any of the other processes in that same server.

## User Commands
Commands are case-insensitive.
| Command | Description |
|---------|-------------|
| LIST REALMS | Show known realms |
| PLEDGE "REALM" "sigil.jpg" | Send alliance request |
| PLEDGE RESPOND "REALM" ACCEPT/REJECT | Respond to alliance |
| LIST PRODUCTS | Show your products |
| LIST PRODUCTS "REALM" | Show products from ally |
| START TRADE "REALM" | Open shopping list builder |
| PLEDGE STATUS | Show alliance state |
| ENVOY STATUS | Show envoys |
| EXIT | Shutdown Maester and notify allies |

## Project Structure
```bash
/src
    maester.c
    *.c 
/include
    *.h
/data
    *.dat
    /dragonstone
        dragonstone.png
        dragonstone_stock.db
    /thevale
        thevale.png
        thevale_stock.db
    /kingslanding
        kingslanding.png
        kingslanding_stock.db
    /stark
        stark.png
        stark_stock.db
    /targaryen
        targaryen.png
        targaryen_stock.db
Makefile
README.md
```

## Authors
- Alex Verdú
- Èlia Clavaguera
