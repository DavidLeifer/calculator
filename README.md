# calculator

Calculator written using C and without bitwise operators and integer arrays.

### Index

- [Version Log](./src/README.md)

  - Contains todo and issue list.

  - Also called 'VERSION_LOG.md'.

- [Specifications](#specifications)

- [Usage](#usage)

- [Features](#features)

  - [0.) Binary arithmatic](#0-binary-arithmatic)

  - [1.) Text user interface](#1-text-user-interface)

  - [2.) Graphical user interface (GUI)](#2-graphical-user-interface-gui)

### Specifications

RaspberryPi 4b aarch64

Debian GNU/Linux 12 (bookworm)

X.Org X Server 1.21.1.7

X Protocol Version 11, Revision 0

- X11 is not used in most linux distributions by default and might be discontinued.

Operating system workflow:

1. Install debian or ubuntu server command line (headless - no GUI) from the official imager.

2. Install X11.

Read about the computer:

- [RaspberryPi Documentation](https://www.raspberrypi.com/documentation/computers/os.html)

- Google: 'university machine organization and assembly class'

- Learn 'C' syntax



### Usage



(after downloading the folder):

```
gcc main.c ./src/*.c -o calculator200 && ./calculator200
```

Compile specific files by listing:

```
gcc main.c binaryFunctions.c arithmatic.c userInput.c -o binary && ./binary
```

![History window](./images/HistoryWindowScreenSizeZero.gif)



### Features:



##### 0.) Binary arithmatic



- Depends on built-in C headers:

```
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
```

- Mostly uses 'char[]' arrays (1 byte) instead of 'int' arrays (4 bytes).

  - I was learning C and didn't understand heap vs stack memory so there are a lot of 'malloc()' uses. I'm guessing the fastest is one giant C file without functions.

  - Decimal limit is ~200 without a loop and is similar to computer hardware while avoiding electrical fires.

- [/src/arithmatic.c](/src/arithmatic.c)

  - Binary addition and utility functions for subtraction and multiplication.

- [/src/binaryChar.c](/src/binaryChar.c)

  - Converts decimal 'int' to binary 'int' and back to decimal for the interfaces.

- [/src/arithmaticSteps.c](/src/arithmaticSteps.c)

  - Runs binary addition, subtraction, and multiplication (Todo - division).

  - 'window.c' utilizes an abbreviated division that rounds numbers (GUI section).



##### 1.) Text user interface



```

Enter two numbers less than 200
with arithmatic operators
+  ,  -  ,  *  ,  /  ,  **

Example: 1 + 1 (press enter):

_____________________________

```

- [/src/userInput.c](/src/userInput.c)

- Formats user input and writes to a '.log' file.

- Used in "interface.c" 'textGUI()'.

- [/src/interface.c](/src/interface.c)

- Runs the functions from 'userInput.c'.



##### 2.) Graphical user interface (GUI)



- Written without the X11 library. Information from Google AI to avoid documentation.

- Three screen sizes that mimic smartphone, tablet, desktop device orientation.

- Screensize 0.)

  - Smartphone.

![Screensize zero](./images/ScreenSizeZero.gif)

- Screensize 1.)

  - Tablet or desktop.

![Screensize one](./images/ScreenSizeOne-1.png)

- Resizes buttons using powers of 2 division to reduce nested loops.

- Screensize 2.)

  - Not determined.


