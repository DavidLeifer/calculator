#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// Set two structs and several variables
// https://www.man7.org/linux/man-pages/man7/unix.7.html
// used in "server.c" and "client.c" for window.
#include <sys/socket.h>
#include <sys/un.h>
// ./usr/include/unistd.h
#include <unistd.h>

#include "arithmaticSteps.h"
#include "binaryChar.h"
#include "struct.h"
#include "utility.h"

// Arithmatic and logs the file.
#include "interface.h"
#include "userInput.h"

/*
  Steps to build a window using sockets without graphic libraries Xlib or sdl2+.
  Notes while writing the code with internet help is at the end of the file. The
  orignal documents from the 1990s are heavily advertised and full of spam.

  0) Formats 'mallocPath' in 'xauthority()' through 'charAuthorityPath()' and
     'openAuthority()' to retrieve the cookie from '~/.Xauthority' file.
     These functions return a struct 'xAuthorityRequest' and are run in
     'serverConnect()' located below.
  1) Socket is opened with structs from 'un.h' and 'socket.h' at standard
     Unix path /tmp/.X11-unix/X0.
  2) Connection handshake with 'write()' and '.Xauthority' data to bypass GUI security.
  3) Reads the response and extracts the window ID and base resource ID.
  4) Formats a request to draw a window.
     - Opcode 1, 2, 14, 8.
     Numerical button packets are assembled in a while loop with opcode 67, 70.
  5) Draws a window using a 'while' loop to request user input.
       - optional is opcode 42 to resume keyboard input after disabling the window manager in step 4).
  6) Loop asks for numbers with the 'X11' keyboard codes replaced with ASCII.
*/

// 0) Extract MIT-MAGIC-COOKIE-1 from ~/.Xauthority
// Input is the user's path 'userPath'. Returns the path to ".Xauthority".
  // Input is usually "/home/<userName>/"
  // Parse the linux file "/etc/passwd" to get the username
  // user  :password: UID : GID
  // ubuntu:x       : 1000: 1000
  // where regular users are +1000 and loop until finding.
  // similar to snprintf with getenv("HOME") but that returns the
  // linux environmental variable.
  // 'snprintf()' is mostly 'xAuthority()' if user path was extracted
  // from "/etc/password". The goal was not to use 'getenv()' since early
  // versions of Python 2 and 3 required the user to write the environmental variable
  // and was annoying since there were multiple nearly identical OS providers.
  //snprintf(auth_path, sizeof(auth_path), "%s/.Xauthority", getenv("HOME"));
  //char *path = getenv("HOME");
  //printf("aaaaaaaa %s\n", path);
//char* xAuthority(char *userPath) {
char* xAuthority(char userPath[]) {
  int userPathLength = charLength(userPath);
  //char *charAuthority = malloc(12 * sizeof(char));
  //strcpy(charAuthority, ".Xauthority");
  char charAuthority[12] = ".Xauthority";
  struct threeInt charAuthorityPath = charAppend(userPath, userPathLength, charAuthority, 12, 0);
  //free(userPath);
  //free(charAuthority);
  // printf("%s\n", charAuthorityPath.string);
  return charAuthorityPath.string;
}

// 0) Opens '~/.Xauthority' using 'charAuthorityPath[]' and returns 'xAuthorityRequest' struct.
char* openAuthority(char *charAuthorityPath) {
  // https://stackoverflow.com/questions/70932880/what-is-the-internal-format-of-xauthority-file
  FILE *file = fopen(charAuthorityPath, "rb");
  char buffer[256];
  // Reads the file into 'buffer[]' with the number of items 'bufferItems'.
  int bufferItems = fread(buffer, sizeof(char), sizeof(buffer), file);
  buffer[bufferItems] = '\0';
  fclose(file);
  // Slices 'buffer[]' with 'slice()' from "utility.h".
  int familyStart = 0;
  int familyEnd = 2;
  char *family = slice(buffer, familyStart, familyEnd);
  unsigned short addressLength = buffer[3];
  int addressStart = 4;
  int addressEnd = 14;
  char *address = slice(buffer, addressStart, addressEnd);
  int nameStart = 20;
  int nameEnd = 37;
  char *name = slice(buffer, nameStart, nameEnd);
  unsigned short dataLength = buffer[39];
  int cookieStart = 40;
  int cookieEnd = 55;
  char *cookie = slice(buffer, cookieStart, cookieEnd);
  // Returning the requested '.Xauthority' data.
  // Keeping it char[]
  int intRequest = 48;
  char *mallocRequest = malloc(intRequest * sizeof(char));
  strcpy(mallocRequest, "a");
  mallocRequest[0] = 108; // ASCII for 'l';
  mallocRequest[1] = 0;
  mallocRequest[2] = 0b001011; // 11;
  mallocRequest[3] = 0;
  mallocRequest[4] = 0;
  mallocRequest[5] = 0;
  mallocRequest[6] = 0b010010; // 18;
  mallocRequest[7] = 0;
  mallocRequest[8] = 0b010000; // 16;
  mallocRequest[9] = 0;
  mallocRequest[10] = 0;
  mallocRequest[11] = 0;
  // Name with padding of three extra zeros.
  int i = 12;
  int j = 0;
  while (i < 33) {
    if (i == 32) {
      break;
    }
    else if (i < 30) {
      mallocRequest[i] = name[j];
    }
    else {
      mallocRequest[i] = 0;
    }
    i++;
    j++;
  }
  // The 'cookie' data into an int array.
  int k = 0;
  while (i < intRequest) {  // 48
    mallocRequest[i] = cookie[k];
    i++;
    k++;
  }
  // free() the char[].
  free(family);
  free(address);
  free(name);
  free(cookie);
  return mallocRequest;
}

// 2) Extract 'parentWindowID' and 'windowID' for 'createWindow' 'write()'
//    in 'drawWindow()' through 'serverConnect()'.
int getScreenOffset(char *readSock) {
  // Finds the length of the OS vendor and does not account for spaces.
  // For example default Linux Ubuntu is "The X.org foundation" and
  // is 20 characters long. Other distributions might have more or less.
  int i = 0;
  int vendorLength = 0;
  while (i < 65) {
    if ((i > 31) && (readSock[i] > 32 && readSock[i] < 127)) {
      //printf("%d  readSock = %c\n", i, readSock[i]);
      vendorLength++;
    }
    else {
      //printf("%d\n", i);
    }
    i++;
  }
  // Since there are two spaces, 'vendorLength' is incremented by 3 and
  // rounded down to a multiple of four. 'vendorRound' should be '20'.

  int vendorRound = (vendorLength + 3) & ~3;
  //printf("vendor length multiple of 4 bytes = %d\n", vendorRound);
  // 'readSock[29]' is minus '8' to account for the first 'read()' that's
  // used to calculate the remaining bytes in the socket 'write()'.
  // The times '8' is unrelated.
  int numberFormats = readSock[21] * 8;
  // 'screenOffset' is also subtracted '8' digits from the usual
  // 40th character in 'readSock[]' = '32'.
  int screenOffset = numberFormats + vendorRound + 32;

  if (vendorRound == 20) {
    return screenOffset;
  }
  else {
    printf("'getScreenOffset' failed for 'getParentWindowID()', check 'vendorRound' length.");
    return 0;
  }
}

// 2a) 'windowID' function is used in 'createWindowBuffer' and all the other
//     'write()' requests i.e. 'getGeometry' or 'mapWindowBuffer'.
struct fourInt getWindowID(char *readSock) {
  struct fourInt windowID;
  // 'windowID' is 12-15 from the 'read()' char[] but
  // the first 'read()' length is '8'.
  windowID.one = readSock[4];
  windowID.two = readSock[5];
  windowID.three = readSock[6];
  windowID.four = readSock[7];
  return windowID;
}

// 2b) 'gcID' function is used in 'write()' requests i.e. 'createGC',
//     'polyRectangle', 'polyFillRectangle'. There is a longer explanation and
//      there is seems to be a writeable range for 'graphic context ID'. This one
//      is 'windowID' plus 2 but for larger program GUI there would probably a
//      more exact method of generating ID for each graphic object so they don't conflict.
struct fourInt getGCID(char *readSock, struct fourInt windowID) {
  struct fourInt gcID;
  gcID.one = readSock[4] + 2;
  gcID.two = readSock[5];
  gcID.three = readSock[6];
  gcID.four = readSock[7];

  // The internet did not want to answer this question:
  // The 'resource_id_mask' (windowID) and 'resource_id_base' is the first char[]
  // response. Since the first char[8] captures the first 8 elements, the values are
  // are 'readSock - 8'. You could not use 'windowID' to save 4 bytes but it is less clear.
  //         Blank char[] readSock[4]-[7]  readSock[0]-[3]

  // the setup for ID might be more complciated later on.
  // base - this is used as the windowID but computer said not to.
  //printf("gcID 1-4: %d  %d  %d  %d\n", readSock[0], readSock[1], readSock[2], readSock[3]);
  // int id_base = 12143104;  // 12,143,104 (readSock 0-4)
  // int id_mask = 111303168; // 111,303,168 (readSock 4-7)

  //int min_val = id_base | 1;
  //int max_val = id_base | id_mask;
  //printf("id_base: %d  id_mask: %d  min_val: %d  max_val: %d\n", id_base, id_mask, min_val, max_val);
  // min_val: 12,143,105  max_val: 112,941,568
  //printf("windowID 1-4: %d  %d  %d  %d\n", windowID.one, windowID.two, windowID.three, windowID.four);

  // acceptable range might be between 2 - 4 million
  //printf("gcID 1-4: %d  %d  %d  %d\n", readSock[0], readSock[1], readSock[2], readSock[3]);

  /*
  // The provided example increments the gcID for other graphic changing. Or you could + 1
  // and manually calculate if there is an overflow.
  // 'windowID' is 12-15 from the 'read()' char[] but the first 'read()'
  // length is '8'. (minus 8 elements).
  // Bytes 12–15: resource_id_mask.
  // Bytes 8–11: resource_id_base.
  unsigned char counter[4];
  // & bitwise compares each bit and sets to '1' only if both are '1'.
  // | bitwise compares each bit and sets to '1' if either are '1'.
  gcID.one = (counter[0] & windowID.one) | readSock[0];
  gcID.two = (counter[1] & windowID.two) | readSock[1];
  gcID.three = (counter[2] & windowID.three) | readSock[2];
  gcID.four = (counter[3] & windowID.four) | readSock[3];
  // Helper function to increment a 4-byte array like a standard integer (handles carrying)
  // used in button loop.
  void increment_counter_array(unsigned char *counter) {
    if (++counter[0] == 0) {       // If byte 0 overflows, carry to byte 1
        if (++counter[1] == 0) {   // If byte 1 overflows, carry to byte 2
            if (++counter[2] == 0) {
                ++counter[3];      // Carry to byte 3
            }
        }
    }
  }
  increment_counter_array(x11_counter);
  */

  return gcID;
}

// 2c) Functions to exchange identification data with X11 GUI.
//     'parentWindowID' is used with 'createWindowBuffer' in "drawWindow()".
struct fourInt getParentWindowID(char *readSock, int screenOffset) {
  struct fourInt parentWindowID;
  parentWindowID.one = readSock[screenOffset];
  parentWindowID.two = readSock[screenOffset + 1];
  parentWindowID.three = readSock[screenOffset + 2];
  parentWindowID.four = readSock[screenOffset + 3];
  return parentWindowID;
}

// 2d) Used in 'createWindowBuffer'.
struct fourInt getVisualID(char *readSock, int screenOffset) {
  int visualScreenOffset = screenOffset + 32;
  struct fourInt visualID;
  visualID.one = readSock[visualScreenOffset];
  visualID.two = readSock[visualScreenOffset + 1];
  visualID.three = readSock[visualScreenOffset + 2];
  visualID.four = readSock[visualScreenOffset + 3];
  free(readSock);
  return visualID;
}

////////////////////////////////////////////////////
// Explanation:
// 'drawWindow()' is called after steps 0-3 in 'serverConnect()' and input is several struct
// containing windowID information from the initial socket connection's 'read()' in 'serverConnect()'.
// 4) Uses window, parent ID, and manipulates the signed/unsigned char[] minimum with
// byte encoding to send packets containing window drawing information to the 'X11' server.
//   Opcode 1, 2, 14, 55
//   createWindowBuffer, changeWindowAttributes, getGeometry, createGC
//                                             /\ there's another opcode 2 to disable the window
//                                                manager which removes the top bar and allows
//                                                specific X,Y coordinates.
// There is a 'read()' after 'getGeometry' that returns if the previous 'write()' were successful.
// The returned first value is '1', the while loop in step 6 begins.
// 5) Opcode 8 - send 'MapWindowBuffer' - char[] to draw the window with the above listed attributes.
//    Opcode 67, 70 packets are assembled with 'while' loops.
//      - optional is opcode 42 to resume keyboard input after disabling the window manager in 4).
// 6) Continuous while loop asking for int user input with the 'X11' keyboard codes replaced with ASCII.
//    'polyRectangle' and 'polyFillRectangle' wait for 'eventCode' 12 or 'Expose' event.

//////////////////////////////////////////////////////////////////////////
// 4) This is a long explanation to capture user input for opcode 1 and 2:
  // Note from internet: "If you plan to use CWOverrideRedirect, your Request Length needs to change
  //        to 9,your value mask at byte 28 needs to be 0x00000200, and you must append 4 more bytes
  //        containing the value 1 at the end of the buffer." may or may not be accurate.

  /*
  // not sure what [8] and [9] do.  2  "Lowest byte of 0x00000802 (CWBackPixel flag)" and
                                    8  "Highest active byte of 0x00000802 (CWEventMask flag)"
                                   // if you comment either out the background color is clear.
                                   // and if you change the high value to 4 instead of 8 it's the same window.

    // CWOverrideRedirect - 0x00004000 -    0b100000000000000  - 16384

    // This list is in hexidecimal but 'changeWindowAttributes' is mostly binary.
    // changeWindowAttributes[16] and [17] are a range of events to be captured with 'read()'    char[] int max is 128 (above) a>
    // "to listen for key presses and window exposure at the same time"                          you'd have to use an int array
    // For a calculator, you only need mouse button events but for other applciations            /\
                                                                                                 ints are 4 bytes vs char[] 1 by>

    // Key press            0x00000001
    // Event exposure       0x00008000 -    0b1000000000000000 - 32768

    // CWEventMask          0x00000800 -    0b100000000000     - 2048

    Core X11 Event Mask OptionsWhen using ChangeWindowAttributes, the value mask flag CWEventMask is 0x00000800.
    The actual event options you pass in the value list to select which events your window receives are defined below
    in hexadecimal format:
      Keyboard Events             0x00000001 (KeyPress): Fires when a key is pressed down.
                                  0x00000002 (KeyRelease): Fires when a key is released.
      Mouse Button Events         0x00000004 (ButtonPress): Fires when a mouse button is clicked.
                                  0x00000008 (ButtonRelease): Fires when a mouse button is released.
      Mouse Motion Events         0x00000010 (EnterWindow): Pointer enters the window boundaries.
                                  0x00000020 (LeaveWindow): Pointer leaves the window boundaries.
                                  0x00000040 (PointerMotion): Pointer moves inside the window.
     Window Exposure & Rendering  0x00008000 (Exposure): Part of the window becomes visible and needs redrawing.
     Window Lifetime & Management 0x00020000 (StructureNotify): Window is resized, moved, or destroyed.
                                  0x00040000 (ResizeRedirect): Intercepts resize requests from window managers.
                                  0x00100000 (PropertyChange): Window properties (like titles) are altered.
  */

  // 6) Applicable to the continuous loop.
  // Physical key matrix index
  // 'X11' is not used in recent ubuntu or debian distributions anymore since it was
  // replaced by 'Wayland'. Linux on 'X11' regardless of hardware mostly uses 'ASCII - 39' for
  // number entries. One way is to make a char[] but loops in the continuing 'while' loop is
  // computational expensive. Since a calculator only needs numerical input, a conditional
  // will be used to hardcode each number. The concept is similar to hardware with limited
  // space for transistors but is probably more like the hardware instructions.
  // responseWindowInput[1] + 39;
  // i.e.  10               + 39 = 49
  //                             = 1

  // 36 = enter
  // 9 = esc
  // 61 = delete
  // GetKeyboardMapping also exists to avoid hardcoding for other keyboards.

  // You could probably alter the standard library to bypass the 'enter' requirement
  // for 'getchar();' and do something similar but 'C' and linux versions change very often.

///////////////////////////////////
// This information is more useful.
///////////////////////////////////
// unsigned char is  0 - 255
// signed char is -127 - 127
// little-endian byte-ordering allows larger numbers with
// four 1-byte elements representing a 32 bit integer.
//        [28] 128               =  128     +
//        [29] 62 ( * 256)       =  15872   +
//        [30] 0  ( * 65536)     =  ( 0 ) ) +
//        [31] 0  ( * 26777216)  =  ( 0 ) )
//                               =  16,000

void drawWindow(struct fourInt windowID, struct fourInt gcID, struct fourInt parentWindowID, struct fourInt visualID) {
  // 4) Construct the CreateWindow packet (Opcode 1)
  // Width of the window.
  // These are reused in the 'textBorder' to display input and receive keyboard input.
  int windowLowWidth = 74;
  int windowHighWidth = 1;
  // Height of the window.
  int windowLowHeight = 184;
  int windowHighHeight = 1;

  unsigned char createWindowBuffer[32];
  // You can use regular decimals but input is 8-bit to retain > 256 binary.
  // '0b' doesn't count as a bit.
  // Opcode '1' = CreateWindow
  createWindowBuffer[0] = 0b00000001;
  createWindowBuffer[1] = 0; // original value: 0 // suggested "Depth must match visualID depth (24 or 32)"
  // Request length low byte: 8 words total (8 * 4 = 32 bytes)
  createWindowBuffer[2] = 0b00001000;
  createWindowBuffer[3] = 0;
  // Window ID
  createWindowBuffer[4] = windowID.one;
  createWindowBuffer[5] = windowID.two;
  createWindowBuffer[6] = windowID.three;
  createWindowBuffer[7] = windowID.four;
  // Parent window ID
  createWindowBuffer[8] = parentWindowID.one;
  createWindowBuffer[9] = parentWindowID.two;
  createWindowBuffer[10] = parentWindowID.three;
  createWindowBuffer[11] = parentWindowID.four;
  // Setting X from left to right
  createWindowBuffer[12] = 0;
  createWindowBuffer[13] = 0b00000100; // 4 X 256 maybe
  // Setting Y from top to bottom
  createWindowBuffer[14] = 0b11111010; // 250 X 1
  createWindowBuffer[15] = 0;
  // Width of the window.
  createWindowBuffer[16] = windowLowWidth;
  createWindowBuffer[17] = windowHighWidth;
  // Height of the window.
  createWindowBuffer[18] = windowLowHeight;
  createWindowBuffer[19] = windowHighHeight;
  // Border width.
  createWindowBuffer[20] = 0b00000001;
  // Border class.
  createWindowBuffer[21] = 0;
  // Window class - '1' means InputOutput window
  // and use 'visualID[]' in [24]-[27].
  createWindowBuffer[22] = 0b00000001;
  // Copy Parent ID with '0'
  //createWindowBuffer[22] = 0;
  createWindowBuffer[23] = 0;
  createWindowBuffer[24] = visualID.one;
  createWindowBuffer[25] = visualID.two;
  createWindowBuffer[26] = visualID.three;
  createWindowBuffer[27] = visualID.four;
  // CWOverrideRedirect value is '1'.
  createWindowBuffer[28] = 0;
  createWindowBuffer[29] = 0;
  createWindowBuffer[30] = 0;
  createWindowBuffer[31] = 0;
  //createWindowBuffer[32] = '\0';

  // 4) 'changeWindowAttributes' socket request (Opcode 2).
  char changeWindowAttributes[20];
  changeWindowAttributes[0] = 0b00000010;     // Opcode 2
  changeWindowAttributes[1] = 0;              //
  changeWindowAttributes[2] = 0b00000101;     // Request length ( n / 4) = 5
  changeWindowAttributes[3] = 0;
  changeWindowAttributes[4] = windowID.one;
  changeWindowAttributes[5] = windowID.two;
  changeWindowAttributes[6] = windowID.three;
  changeWindowAttributes[7] = windowID.four;
  changeWindowAttributes[8] = 0b00000010;     // 2 CWBackPixel   - the background - defines which attributes are being>
  changeWindowAttributes[9] = 0b00001000;     // 8 CWBorderPixel - na
  changeWindowAttributes[10] = 0;
  changeWindowAttributes[11] = 0;
  changeWindowAttributes[12] = 225;    // B  Background color - mostly grey.
  changeWindowAttributes[13] = 225;    // G
  changeWindowAttributes[14] = 225;    // R
  changeWindowAttributes[15] = 0;             //
  // Input Value List - The Event Mask (4 bytes, Little-Endian)
  // KeyPress + KeyRelease + ButtonPress + ButtonRelease + PointerMotion
  // Combined Input Mask (79)
  // KeyPress (0x00000001) + KeyRelease (0x00000002) = 0x00000003
  // ButtonPress (0x00000004) + ButtonRelease (0x00000008) = 0x0000000C
  // PointerMotion (Mouse movement) = 0x00000040
  // This got altered to capture the 'Expose' event in the continuous loop step 6).
  //   'eventCode' 7 and 8 can be read with smaller 'opcode 2' values that track if the mouse leaves the
  //   window using 'LeaveWindowMask' (32) and 'PointerMotionMask' (64) for continuous XY coordinates.
  // changeWindowAttributes[16] = 0b01001111;
  //                            = 0;
  //                            ... etc
  // + the 'Expose' redraw event is 0x800D or '32781'
  // 0D, 80
  // 13, 128
  //changeWindowAttributes[16] = 13;
  //changeWindowAttributes[17] = 128;
  // 32877 ('structureNotifyMask') + 131072 (the previous value) = 163949
  changeWindowAttributes[16] = 109;
  changeWindowAttributes[17] = 128;
  changeWindowAttributes[18] = 2;
  changeWindowAttributes[19] = 0;

  // 4) 'CWOverrideRedirect' using 'ChangeWindowAttributes'
  /*
  unsigned char overrideRedirect[16];
  overrideRedirect[0] = 0b00000010;           // Opcode 2 (ChangeWindowAttributes)
  overrideRedirect[1] = 0;
  overrideRedirect[2] = 0b00000100;           // Length = 4 words 16
  overrideRedirect[3] = 0;
  overrideRedirect[4] = windowID.one;
  overrideRedirect[5] = windowID.two;
  overrideRedirect[6] = windowID.three;
  overrideRedirect[7] = windowID.four;
  overrideRedirect[8] = 0;                    // Value Mask 0 X 1
  overrideRedirect[9] = 0b00000010;           //          512 X 2 (CWOverrideRedirect flag)
  overrideRedirect[10] = 0;
  overrideRedirect[11] = 0;
  overrideRedirect[12] = 0b00000001;          // CWOverrideRedirect value is '1' - bypasses window manager.
  overrideRedirect[13] = 0;
  overrideRedirect[14] = 0;
  overrideRedirect[15] = 0;
  */

  // 4) Geometry packet.
  unsigned char getGeometry[8];
  getGeometry[0] = 14;
  getGeometry[1] = 0;
  getGeometry[2] = 0b00000010;
  getGeometry[3] = 0;
  getGeometry[4] = windowID.one;
  getGeometry[5] = windowID.two;
  getGeometry[6] = windowID.three;
  getGeometry[7] = windowID.four;

  // 4) opcode 55 change the rectangle border color
  unsigned char createGC[20];
  createGC[0] = 55; // CreateGC
  createGC[1] = 0;
  createGC[2] = 5; // Bytes 2-3: Request length in 4-byte units (24 bytes / 4 = 6)
  createGC[3] = 0;
  createGC[4] = gcID.one;
  createGC[5] = gcID.two;
  createGC[6] = gcID.three;
  createGC[7] = gcID.four;
  createGC[8] = windowID.one;
  createGC[9] = windowID.two;
  createGC[10] = windowID.three;
  createGC[11] = windowID.four;
  // Bytes 12-15: Value Mask (Bit 2 is Foreground attribute -> 0x00000004)
  createGC[12] = 4;
  createGC[13] = 0;
  createGC[14] = 0;
  createGC[15] = 0;
  // BGR color - black.
  //createGC[16] = 255;
  //createGC[17] = 255;
  //createGC[18] = 255;
  createGC[16] = 0;
  createGC[17] = 0;
  createGC[18] = 0;
  createGC[19] = 0;

  // Opcode 45 - button fontid - size 20
  int gcIDTwo = 1;
  int gcIDThree = 2;
  // 'fillRectangle'
  int gcIDFour = 3;
  // 'textPolyfill'
  int gcIDFive = 4;
  // 'textPolyfill'
  int gcIDSix = 5;

  // Opcode 45 - button fontid - size 10
  int gcIDSeven = 6;
  int gcIDEight = 7;


  // 4) opcode 55 color for 'buttonPolyfill'
  unsigned char createGCrectangle[20];
  createGCrectangle[0] = 55; // createGCrectangle
  createGCrectangle[1] = 0;
  createGCrectangle[2] = 5; // Bytes 2-3: Request length in 4-byte units (24 bytes / 4 = 5)
  createGCrectangle[3] = 0;
  createGCrectangle[4] = gcID.one + gcIDFour;
  createGCrectangle[5] = gcID.two;
  createGCrectangle[6] = gcID.three;
  createGCrectangle[7] = gcID.four;
  createGCrectangle[8] = windowID.one;
  createGCrectangle[9] = windowID.two;
  createGCrectangle[10] = windowID.three;
  createGCrectangle[11] = windowID.four;
  // Bytes 12-15: Value Mask (Bit 2 is Foreground attribute -> 0x00000004)
  createGCrectangle[12] = 4;
  createGCrectangle[13] = 0;
  createGCrectangle[14] = 0;
  createGCrectangle[15] = 0;
  // BGR color - darker grey
  createGCrectangle[16] = 207;
  createGCrectangle[17] = 207;
  createGCrectangle[18] = 207;
  createGCrectangle[19] = 0;

  // 4) opcode 55 color for the text input window.
  unsigned char createGCtextPolyfill[20];
  createGCtextPolyfill[0] = 55; // createGCtextPolyfill
  createGCtextPolyfill[1] = 0;
  createGCtextPolyfill[2] = 5; // Bytes 2-3: Request length in 4-byte units (24 bytes / 4 = 6)
  createGCtextPolyfill[3] = 0;
  createGCtextPolyfill[4] = gcID.one + gcIDFive;
  createGCtextPolyfill[5] = gcID.two;
  createGCtextPolyfill[6] = gcID.three;
  createGCtextPolyfill[7] = gcID.four;
  createGCtextPolyfill[8] = windowID.one;
  createGCtextPolyfill[9] = windowID.two;
  createGCtextPolyfill[10] = windowID.three;
  createGCtextPolyfill[11] = windowID.four;
  // Bytes 12-15: Value Mask (Bit 2 is Foreground attribute -> 0x00000004)
  createGCtextPolyfill[12] = 4;
  createGCtextPolyfill[13] = 0;
  createGCtextPolyfill[14] = 0;
  createGCtextPolyfill[15] = 0;
  // BGR color - white.
  createGCtextPolyfill[16] = 255;
  createGCtextPolyfill[17] = 255;
  createGCtextPolyfill[18] = 255;
  createGCtextPolyfill[19] = 0;

  // 4) opcode 55 color for the hover button color change when 'eventCode == 6'.
  unsigned char createGCHover[20];
  createGCHover[0] = 55; // createGCHover
  createGCHover[1] = 0;
  createGCHover[2] = 5; // Bytes 2-3: Request length in 4-byte units (24 bytes / 4 = 5)
  createGCHover[3] = 0;
  createGCHover[4] = gcID.one + gcIDSix;
  createGCHover[5] = gcID.two;
  createGCHover[6] = gcID.three;
  createGCHover[7] = gcID.four;
  createGCHover[8] = windowID.one;
  createGCHover[9] = windowID.two;
  createGCHover[10] = windowID.three;
  createGCHover[11] = windowID.four;
  // Bytes 12-15: Value Mask (Bit 2 is Foreground attribute -> 0x00000004)
  createGCHover[12] = 4;
  createGCHover[13] = 0;
  createGCHover[14] = 0;
  createGCHover[15] = 0;
  // BGR color - darkest grey.
  createGCHover[16] = 175;
  createGCHover[17] = 175;
  createGCHover[18] = 175;
  createGCHover[19] = 0;

  // 5) Construct the MapWindow packet (Opcode 8)
  unsigned char mapWindowBuffer[8];
  mapWindowBuffer[0] = 0b00001000;      // Opcode 8
  mapWindowBuffer[1] = 0;               // Unused padding byte
  mapWindowBuffer[2] = 0b00000010;      // Request length low byte 2
  mapWindowBuffer[3] = 0;               //
  mapWindowBuffer[4] = windowID.one;    // New window ID
  mapWindowBuffer[5] = windowID.two;    //
  mapWindowBuffer[6] = windowID.three;  //
  mapWindowBuffer[7] = windowID.four;   //
  // the 32 byte response has 12-19 for x,y,width,height information.

  // 5) 'polyRectangle' opcode 67 for border
  // 20 rectangle borders arranged in 4 X 5 format used for clicking screen buttons in step
  // 6 that records user input.


  // To resize with the window size, use the dimensions of the window to change the button dimension
  // values in step 6 to redraw the butons. The most efficient method is having three predesignated layouts
  // and resize. The default window dimensions are below.
  //
  //  s = screen text input -> opcode 76 (imageText8) write text -> opcode 45 (openFont) resize -> fontid
  //     - text box accepts things like 'sqrt()' and other common inputs
  //
  //   ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
  //  {                              }                                 20  <> = switch buttons
  //   ______________                }  0.) 4 X 5 = 20     1.) 8 X 5 = 40   o = todo scientific
  //   -----         ]               }     -------------      _____________________________________
  //  |     |        ]               }    | s s s s s s |    [                                      ]
  //  |     |        ]               }    | s s s s s s |    [ s s s s s s s s s s s s s s s s s s  ]
  //  | 0.) |        ]               }    |             |    [ s s s s s s s s s s s s s s s s s s  ]
  //   -----         ]               }    | c  x  %  /  |    [ s s s s s s s s s s s s s s s s s s  ]
  //  [              ]               }    | 7  8  9  *  |    [                                      ]
  //  [              ]               }    | 4  5  6  -  |    [ <>  rad  sqrt  |x|  c    X    %    / ]
  //  [      1.)     ]               }    | 1  2  3  +  |    [                                      ]
  //  [ ____________ ]               }    | () 0 . =    |    [ sin  cos  tan  pi   7    8    9    * ]
  //  {                              }     -------------     [                                      ]
  //  {                              }                       [ ln   log  1/x  e    4    5    6    - ]
  //  {                              }                       [                                      ]
  //  {                         2.)  }                       [ e^2  x^2  x^x  +/-  1    2    3    + ]
  //   ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~                        [                                      ]
  //                                                         [ o    o    o    o    ()   0    .    = ]
  //                                                         [ ____________________________________ ]
  //
  // Setting X from left to right
  //createWindowBuffer[12] = 0;
  //createWindowBuffer[13] = 0b00000100; // 4 X 255
  // Setting Y from top to bottom
  //createWindowBuffer[14] = 0b11111010; // 250 X 1
  //createWindowBuffer[15] = 0;

  //createWindowBuffer[16] = 84; // width of button: 50 padding: 10
  //createWindowBuffer[17] = 1;

  //createWindowBuffer[18] = 194 // width of button: 50 padding: 10;
  //createWindowBuffer[19] = 1;

    // 2.) divide the screensize by 2 and place the buttons from the center.
  //   _____________
  //  |      |      |
  //  |   <- | ->   |
  //  | \/   |   \/ |
  //  |      |      |
  //  |      |      |
  //   -------------

  int intButtonX = 50;       // New row X
  int intButtonXPlus = 50;   // First button X - is incremented with 'buttonXSpace' and reset each now row with 'intButtonX'
  int intButtonY = 100;      // First button Y - is incremented with 'buttonYSpace' every 4 buttons with 'buttonColumns'

  /*
  // the initial while loop that determines buttons location
    // Uses the remainder to start a new row based on 'buttonColumns'.
    if ((i % buttonColumns == 0) && (i != 0)) {
      //printf("\n\n");
      intButtonXPlus = intButtonX;
      intButtonY = intButtonY + buttonYSpace;
    }
  */

  int intButtonWidth = 50;   // First button width
  int intButtonHeight = 50;  // First button height

  // the button width and height are the same in the packet 'write()'
    // buttonBorder[i][16] = intButtonWidth;
    // buttonBorder[i][17] = 0;
    // buttonBorder[i][18] = intButtonHeight;

  int numberButtons = 21;    // n - 1          - the number of buttons + 1 for the 'intButtonY' that increments every 4 buttons (the loop uses 'i < numberButtons' )
  int buttonElements = 20;   //                - used in the packet 'buttonBorder[numberButtons][buttonElements]' and other functions:

  /*
    // Buttons 0 through 'buttonElement' space is incremented.
    // The last button space is from the edge of the window defined in Opcode 1.
    if (i < buttonElements) {
      intButtonXPlus = intButtonXPlus + buttonXSpace;
    }
  */

  int buttonXSpace = 60;     // Space between buttons.
  int buttonYSpace = 60;
  int buttonColumns = 4;     // Number of columns.

  // dynamic example to use in other functions or files (more memory):
  // char (*arrays)[10] = malloc(N * sizeof(*arrays));

  // 5 X 4 = 20 buttons
  // Reused variables in the loop for the int to unsigned char 'buttonBorder[12]-[15]' overflow.
//todo remove eventCode 12, 22, several 6
    int intButtonXPlusRemainder;
    int intButtonXPlusDivision;
// replaced with:
    int intButtonXPlusLow;
    int intButtonXPlusHigh;

  int intButtonYRemainder;
  int intButtonYDivision;
  int i = 1;
  int k = 0;
  // Reused variables in the loop for the int to unsigned char 'buttonBorderXXYY[0]-[3]' overflow.
  int buttonBorderXDivision;
  int buttonBorderXRemainder;
  int buttonBorderX12;
  int buttonBorderX13;
  int buttonBorderYDivision;
  int buttonBorderYRemainder;
  int buttonBorderY14;
  int buttonBorderY15;

  // Opcode 70 'textPolyfill'
  // Background for the text input box (white).
  unsigned char textPolyfill[buttonElements];    // Opcode 70 'textPolyfill'
  textPolyfill[0] = 70;                       // polyFillRectangle
  textPolyfill[1] = 0;
  textPolyfill[2] = 0b00000101;             // '5' Request length ( n / 4)
  textPolyfill[3] = 0;
  // Target Window ID
  textPolyfill[4] = windowID.one;
  textPolyfill[5] = windowID.two;
  textPolyfill[6] = windowID.three;
  textPolyfill[7] = windowID.four;
  textPolyfill[8] = gcID.one + gcIDFive;
  textPolyfill[9] = gcID.two;
  textPolyfill[10] = gcID.three;
  textPolyfill[11] = gcID.four;
  textPolyfill[12] = intButtonX;
  textPolyfill[13] = 0;
  textPolyfill[14] = 10; //50
  textPolyfill[15] = 0;

  // The border of the text input and display box (black).
  unsigned char textBorder[buttonElements];
  textBorder[0] = 67;
  textBorder[1] = 0;
  textBorder[2] = 0b00000101;       // '5' Request length ( n / 4)
  textBorder[3] = 0;
  textBorder[4] = windowID.one;
  textBorder[5] = windowID.two;
  textBorder[6] = windowID.three;
  textBorder[7] = windowID.four;
  textBorder[8] = gcID.one;
  textBorder[9] = gcID.two;
  textBorder[10] = gcID.three;
  textBorder[11] = gcID.four;
  textBorder[12] = intButtonX;      // x
  textBorder[13] = 0;
  // y - The 20 buttons row uses 'intButtonY' = 100
  textBorder[14] = 10; //50
  textBorder[15] = 0;
  //windowLowWidth;      74
  //windowHighWidth;      1
  // Multiple char to represent one larger int for the text box's width.
  // 'intButtonWidth' is the left over space between the last button's right boundary and the
  // end of the window defined by 'windowLowWidth' in Opcode 1. 'intButtonX' is the start
  // of the first button's left boundary.
  int textButtonLowWidth = windowLowWidth - intButtonX - intButtonWidth;
  int textButtonHighWidth = windowHighWidth;
int textButtonLowPlus;
  // If 'textButtonLowWidth' is negative, use a '255' from 'textButtonHighWidth' to reduce.
  if (textButtonLowWidth < 0) {
    textButtonHighWidth = textButtonHighWidth - 1;
    // Borrow 'textButtonHighWidth' to subtract the left and right padding.
    textButtonLowWidth = (windowLowWidth + 255) - intButtonX - intButtonWidth;
  }
  // Width
  textPolyfill[16] = textButtonLowWidth;
  textPolyfill[17] = textButtonHighWidth;
  // Height
  textPolyfill[18] = 60;
  textPolyfill[19] = 0;
  //textBorder[16] = windowLowWidth - 50 - 50; //windowLowWidth - intButtonX - intButtonWidth
  textBorder[16] = textButtonLowWidth;
  textBorder[17] = textButtonHighWidth;
  // Button low height. The padding to the first row of 20 input buttons.
  textBorder[18] = 60;
  textBorder[19] = 0;

  // 5.) Button text opcode 45 (openFont) -> 55 -> 76 (imageText8) - size 20
  unsigned char buttonFont[44];
  buttonFont[0] = 45;
  buttonFont[1] = 0;
  buttonFont[2] = 11;
  buttonFont[3] = 0;
  // fontID
  buttonFont[4] = gcID.one + gcIDThree;
  buttonFont[5] = gcID.two;
  buttonFont[6] = gcID.three;
  buttonFont[7] = gcID.four;
  //buttonFont[8] = windowID.one;
  //buttonFont[9] = windowID.two;
  //buttonFont[10] = windowID.three;
  //buttonFont[11] = windowID.four;
  buttonFont[8] = 29;
  buttonFont[9] = 0;
  buttonFont[10] = 0;
  buttonFont[11] = 0;
  // The XLFD String (Bytes 12 through 40)
  buttonFont[12] = '-';
  buttonFont[13] = '*';
  buttonFont[14] = '-';
  buttonFont[15] = '*';

  buttonFont[16] = '-';
  buttonFont[17] = '*';
  buttonFont[18] = '-';
  buttonFont[19] = '*';

  buttonFont[20] = '-';
  buttonFont[21] = '*';
  buttonFont[22] = '-';
  buttonFont[23] = '*';

  buttonFont[24] = '-';  // -0-480-0-0-
  buttonFont[25] = '2';
  buttonFont[26] = '0';
  buttonFont[27] = '-';

  buttonFont[28] = '*';
  buttonFont[29] = '-';
  buttonFont[30] = '*';
  buttonFont[31] = '-';

  buttonFont[32] = '*';
  buttonFont[33] = '-';
  buttonFont[34] = '*';
  buttonFont[35] = '-';

  buttonFont[36] = '*';
  buttonFont[37] = '-';
  buttonFont[38] = '*';
  buttonFont[39] = '-';

  buttonFont[40] = '*';
  buttonFont[41] = '-';
  buttonFont[42] = 0;
  buttonFont[43] = 0;

  // 5.) Button text opcode 45 size 10.
  unsigned char sizeTenFont[44];
  sizeTenFont[0] = 45;
  sizeTenFont[1] = 0;
  sizeTenFont[2] = 11;
  sizeTenFont[3] = 0;
  // fontID
  sizeTenFont[4] = gcID.one + gcIDEight;
  sizeTenFont[5] = gcID.two;
  sizeTenFont[6] = gcID.three;
  sizeTenFont[7] = gcID.four;

  sizeTenFont[8] = 29;
  sizeTenFont[9] = 0;
  sizeTenFont[10] = 0;
  sizeTenFont[11] = 0;

  // The XLFD String (Bytes 12 through 40)
  sizeTenFont[12] = '-';
  sizeTenFont[13] = '*';
  sizeTenFont[14] = '-';
  sizeTenFont[15] = '*';

  sizeTenFont[16] = '-';
  sizeTenFont[17] = '*';
  sizeTenFont[18] = '-';
  sizeTenFont[19] = '*';

  sizeTenFont[20] = '-';
  sizeTenFont[21] = '*';
  sizeTenFont[22] = '-';
  sizeTenFont[23] = '*';

  sizeTenFont[24] = '-';  // -0-480-0-0-
  sizeTenFont[25] = '1';
  sizeTenFont[26] = '0';
  sizeTenFont[27] = '-';

  sizeTenFont[28] = '*';
  sizeTenFont[29] = '-';
  sizeTenFont[30] = '*';
  sizeTenFont[31] = '-';

  sizeTenFont[32] = '*';
  sizeTenFont[33] = '-';
  sizeTenFont[34] = '*';
  sizeTenFont[35] = '-';

  sizeTenFont[36] = '*';
  sizeTenFont[37] = '-';
  sizeTenFont[38] = '*';
  sizeTenFont[39] = '-';

  sizeTenFont[40] = '*';
  sizeTenFont[41] = '-';
  sizeTenFont[42] = 0;
  sizeTenFont[43] = 0;

  // Opcode 55 - button gcid -> opcode 56 change background or font
  unsigned char buttonGCID[28];
  buttonGCID[0] = 55;
  buttonGCID[1] = 0;
  buttonGCID[2] = 7;
  buttonGCID[3] = 0;

  buttonGCID[4] = gcID.one + gcIDTwo;
  buttonGCID[5] = gcID.two;
  buttonGCID[6] = gcID.three;
  buttonGCID[7] = gcID.four;

  buttonGCID[8] = windowID.one;
  buttonGCID[9] = windowID.two;
  buttonGCID[10] = windowID.three;
  buttonGCID[11] = windowID.four;

  // 0x00000004 | 0x00000008 | 0x00004000  = 0x0000400C
  // 16396 - 16320 = 76
  //buttonGCID[12] = 12; // Bits enabled: Bit 2 (Foreground), Bit 3 (Background), Bit 14 (Font)
  //buttonGCID[13] = 0;
  buttonGCID[12] = 12; // Bit 14 (Font)
  buttonGCID[13] = 64;
  buttonGCID[14] = 0;
  buttonGCID[15] = 0;

  buttonGCID[16] = 0;  // Foreground color: 0
  buttonGCID[17] = 0;
  buttonGCID[18] = 0;
  buttonGCID[19] = 0;

  buttonGCID[20] = 0;    // Background color: 0
  buttonGCID[21] = 0;
  buttonGCID[22] = 0;
  buttonGCID[23] = 0;

  buttonGCID[24] = gcID.one + gcIDThree;  // fontid from Opcode 45.
  buttonGCID[25] = gcID.two;
  buttonGCID[26] = gcID.three;
  buttonGCID[27] = gcID.four;

  // Opcode 55 - button gcid -> opcode 56 change background or font.
  // 'sizeTenFont' - size 10.
  unsigned char sizeTenFontGCID[28];
  sizeTenFontGCID[0] = 55;
  sizeTenFontGCID[1] = 0;
  sizeTenFontGCID[2] = 7;
  sizeTenFontGCID[3] = 0;

  sizeTenFontGCID[4] = gcID.one + gcIDSeven;
  sizeTenFontGCID[5] = gcID.two;
  sizeTenFontGCID[6] = gcID.three;
  sizeTenFontGCID[7] = gcID.four;

  sizeTenFontGCID[8] = windowID.one;
  sizeTenFontGCID[9] = windowID.two;
  sizeTenFontGCID[10] = windowID.three;
  sizeTenFontGCID[11] = windowID.four;

  // 0x00000004 | 0x00000008 | 0x00004000  = 0x0000400C
  // 16396 - 16320 = 76
  //sizeTenFontGCID[12] = 12; // Bits enabled: Bit 2 (Foreground), Bit 3 (Background), Bit 14 (Font)
  //sizeTenFontGCID[13] = 0;
  sizeTenFontGCID[12] = 12; // Bit 14 (Font)
  sizeTenFontGCID[13] = 64;
  sizeTenFontGCID[14] = 0;
  sizeTenFontGCID[15] = 0;

  sizeTenFontGCID[16] = 0;  // Foreground color: 0
  sizeTenFontGCID[17] = 0;
  sizeTenFontGCID[18] = 0;
  sizeTenFontGCID[19] = 0;

  sizeTenFontGCID[20] = 0;    // Background color: 0
  sizeTenFontGCID[21] = 0;
  sizeTenFontGCID[22] = 0;
  sizeTenFontGCID[23] = 0;

  sizeTenFontGCID[24] = gcID.one + gcIDEight;  // fontid from Opcode 45.
  sizeTenFontGCID[25] = gcID.two;
  sizeTenFontGCID[26] = gcID.three;
  sizeTenFontGCID[27] = gcID.four;



  // The packet used to specify the first character in the button text.
  unsigned char charButtonText[numberButtons - 1]; // + 2
  charButtonText[0] = ' '; //  ( )
  charButtonText[1] = ' '; //  d e l     'delete one character'
  charButtonText[2] = '%';
  charButtonText[3] = '/';

  charButtonText[4] = '7';
  charButtonText[5] = '8';
  charButtonText[6] = '9';
  charButtonText[7] = '*';

  charButtonText[8] = '4';
  charButtonText[9] = '5';
  charButtonText[10] = '6';
  charButtonText[11] = '-';

  charButtonText[12] = '1';
  charButtonText[13] = '2';
  charButtonText[14] = '3';
  charButtonText[15] = '+';

  charButtonText[16] = 'c';
  charButtonText[17] = '0';
  charButtonText[18] = '.';
  charButtonText[19] = '=';

  unsigned char charButtonTextOne[41 - 1];
  charButtonTextOne[0] = ' '; // <>
  charButtonTextOne[1] = ' '; // rad
  charButtonTextOne[2] = ' '; // sqrt
  charButtonTextOne[3] = ' '; // |x|
  charButtonTextOne[4] = ' '; // ()
  charButtonTextOne[5] = ' '; // del
  charButtonTextOne[6] = '%';
  charButtonTextOne[7] = '/';

  charButtonTextOne[8] = ' ';  // sin
  charButtonTextOne[9] = ' ';  // cos
  charButtonTextOne[10] = ' '; // tan
  charButtonTextOne[11] = ' '; // pi
  charButtonTextOne[12] = '7';
  charButtonTextOne[13] = '8';
  charButtonTextOne[14] = '9';
  charButtonTextOne[15] = '*';

  charButtonTextOne[16] = ' '; // ln
  charButtonTextOne[17] = ' '; // log
  charButtonTextOne[18] = ' '; // 1/x
  charButtonTextOne[19] = 'e';
  charButtonTextOne[20] = '4';
  charButtonTextOne[21] = '5';
  charButtonTextOne[22] = '6';
  charButtonTextOne[23] = '-';

  charButtonTextOne[24] = ' '; // e^2
  charButtonTextOne[25] = ' '; // x^2
  charButtonTextOne[26] = ' '; // x^x
  charButtonTextOne[27] = ' '; // +/-
  charButtonTextOne[28] = '1';
  charButtonTextOne[29] = '2';
  charButtonTextOne[30] = '3';
  charButtonTextOne[31] = '+';

  charButtonTextOne[32] = 'o'; // tbd might be nothing
  charButtonTextOne[33] = 'o';
  charButtonTextOne[34] = 'o';
  charButtonTextOne[35] = 'o';
  charButtonTextOne[36] = 'c';
  charButtonTextOne[37] = '0';
  charButtonTextOne[38] = '.';
  charButtonTextOne[39] = '=';

  // Additional text requires reusing the last 'char[]' from the previous 'while' loop with
  // new characters to complete the string as specified in 'charMultiButtonText'.
  unsigned char charMultiButtonText[6];
  charMultiButtonText[0] = '(';
  charMultiButtonText[1] = ')';
  charMultiButtonText[2] = ' ';
  charMultiButtonText[3] = 'd';
  charMultiButtonText[4] = 'e';
  charMultiButtonText[5] = 'l';

  // The same method is applied to the larger screen 1.)
  unsigned char charMultiButtonTextOne[89];
  charMultiButtonTextOne[0] = '<';
  charMultiButtonTextOne[1] = '>';
  charMultiButtonTextOne[2] = ' ';

  charMultiButtonTextOne[3] = 'r';
  charMultiButtonTextOne[4] = 'a';
  charMultiButtonTextOne[5] = 'd';
  charMultiButtonTextOne[6] = ' ';

  charMultiButtonTextOne[7] = 's';
  charMultiButtonTextOne[8] = 'q';
  charMultiButtonTextOne[9] = 'r';
  charMultiButtonTextOne[10] = 't';
  charMultiButtonTextOne[11] = ' ';

  charMultiButtonTextOne[12] = '|';
  charMultiButtonTextOne[13] = 'x';
  charMultiButtonTextOne[14] = '|';
  charMultiButtonTextOne[15] = ' ';

  charMultiButtonTextOne[16] = '(';
  charMultiButtonTextOne[17] = ')';
  charMultiButtonTextOne[18] = ' ';

  charMultiButtonTextOne[19] = 'd';
  charMultiButtonTextOne[20] = 'e';
  charMultiButtonTextOne[21] = 'l';
  charMultiButtonTextOne[22] = ' ';

  charMultiButtonTextOne[23] = ' ';
  charMultiButtonTextOne[24] = ' ';
  //9
  charMultiButtonTextOne[25] = 's';
  charMultiButtonTextOne[26] = 'i';
  charMultiButtonTextOne[27] = 'n';
  charMultiButtonTextOne[28] = ' ';
  //10
  charMultiButtonTextOne[29] = 'c';
  charMultiButtonTextOne[30] = 'o';
  charMultiButtonTextOne[31] = 's';
  charMultiButtonTextOne[32] = ' ';
  //11
  charMultiButtonTextOne[33] = 't';
  charMultiButtonTextOne[34] = 'a';
  charMultiButtonTextOne[35] = 'n';
  charMultiButtonTextOne[36] = ' ';
  //12
  charMultiButtonTextOne[37] = 'p'; // 41
  charMultiButtonTextOne[38] = 'i';
  charMultiButtonTextOne[39] = ' ';

  charMultiButtonTextOne[40] = ' ';
  charMultiButtonTextOne[41] = ' ';
  charMultiButtonTextOne[42] = ' ';
  charMultiButtonTextOne[43] = ' ';

  charMultiButtonTextOne[44] = 'l';
  charMultiButtonTextOne[45] = 'n';
  charMultiButtonTextOne[46] = ' ';

  charMultiButtonTextOne[47] = 'l';
  charMultiButtonTextOne[48] = 'o';
  charMultiButtonTextOne[49] = 'g';
  charMultiButtonTextOne[50] = ' ';

  charMultiButtonTextOne[51] = '1';
  charMultiButtonTextOne[52] = '/';
  charMultiButtonTextOne[53] = 'x';
  charMultiButtonTextOne[54] = ' ';

  charMultiButtonTextOne[55] = ' ';
  charMultiButtonTextOne[56] = ' ';
  charMultiButtonTextOne[57] = ' ';
  charMultiButtonTextOne[58] = ' ';
  charMultiButtonTextOne[59] = ' ';

  charMultiButtonTextOne[60] = 'e';
  charMultiButtonTextOne[61] = '^';
  charMultiButtonTextOne[62] = '2';
  charMultiButtonTextOne[63] = ' ';

  charMultiButtonTextOne[64] = 'x';
  charMultiButtonTextOne[65] = '^';
  charMultiButtonTextOne[66] = '2';
  charMultiButtonTextOne[67] = ' ';

  charMultiButtonTextOne[68] = 'x';
  charMultiButtonTextOne[69] = '^';
  charMultiButtonTextOne[70] = 'x';
  charMultiButtonTextOne[71] = ' ';
  // 28
  charMultiButtonTextOne[72] = '+';
  charMultiButtonTextOne[73] = '/';
  charMultiButtonTextOne[74] = '-';
  charMultiButtonTextOne[75] = ' ';

  charMultiButtonTextOne[76] = ' ';
  charMultiButtonTextOne[77] = ' ';
  charMultiButtonTextOne[78] = ' ';
  charMultiButtonTextOne[79] = ' ';
  // 33
  charMultiButtonTextOne[80] = ' ';
  charMultiButtonTextOne[81] = ' ';
  charMultiButtonTextOne[82] = ' ';
  charMultiButtonTextOne[83] = ' ';
  // 37
  charMultiButtonTextOne[84] = ' ';
  charMultiButtonTextOne[85] = ' ';
  charMultiButtonTextOne[86] = ' ';
  // 40
  charMultiButtonTextOne[87] = ' ';
  // 40 + 1
  charMultiButtonTextOne[88] = ' ';

// The packet used to specify the first character in the button text.
unsigned char clearHistoryText[5];
clearHistoryText[0] = 'C';
clearHistoryText[1] = 'l';
clearHistoryText[2] = 'e';
clearHistoryText[3] = 'a';
clearHistoryText[4] = 'r';
unsigned char clearHistoryButton[4];
unsigned char clearHistory[20];
int clearHistoryWrite;
int clearIterator;
// 'write()' 'Clear' text in button.
clearHistory[0] = 74;
clearHistory[1] = 0;  // 1?
clearHistory[2] = 5;
clearHistory[3] = 0;
clearHistory[4] = windowID.one;
clearHistory[5] = windowID.two;
clearHistory[6] = windowID.three;
clearHistory[7] = windowID.four;
clearHistory[8] = gcID.one + gcIDSeven; // Second fontID and GCID for font size 10.
clearHistory[9] = gcID.two;
clearHistory[10] = gcID.three;
clearHistory[11] = gcID.four;
clearHistory[16] = 1;                    // length of the string
clearHistory[17] = 0;                    // horizontal shift between characters
clearHistory[19] = 0;






  // Opcode 76 is specified in the 'buttonBorder' loop to include XY coordiantes, text, and the rest of the packet integers.
  unsigned char buttonText[numberButtons][buttonElements];
  unsigned char buttonTextOne[41][buttonElements];
  // opcode 67 and 70 for polygon border and polygon fill.
  unsigned char buttonBorder[numberButtons][buttonElements];
  unsigned char buttonPolyfill[numberButtons][buttonElements];

  // 4 * 20 elements since its 2 bytes for 'X' and 2 for 'Y'.
  unsigned char buttonBorderXXYY[80];
  while (i < numberButtons) {
    // 'k' is used to increment elements for 'buttonBorderXXYY[0] - [79]'.
    k = (i - 1) * 4;
    // Accounts for overflow since unsigned char range is 0-255.
    // Each int coordinate is represented with two sequential bytes in the char[].
    // The X or horizontal coordinate.
    if (intButtonXPlus < 256) {
      buttonBorder[i][12] = intButtonXPlus;
      buttonBorder[i][13] = 0;
      // Opcode 76 - text
      buttonText[i][12] = intButtonXPlus + (intButtonWidth / 2) - 6;
      buttonText[i][13] = 0;
      // Opcode 70 - polygon fill.
      buttonPolyfill[i][12] = intButtonXPlus;
      buttonPolyfill[i][13] = 0;
    }
    else {
      // If the incrementing 'intButtonXPlus' is >= 256, it overflows to the next element using division.
      // i.e. buttonBorder[i][12] = 'value'; // below 256
      //      buttonBorder[i][13] = 'value' * 256;
      intButtonXPlusRemainder = intButtonXPlus % 255;
      intButtonXPlusDivision = intButtonXPlus / 255;
      //printf("intButtonXPlusRemainder %d = intButtonXPlus %d  %  256 \n\n", intButtonXPlusRemainder, intButtonXPlus);
      //printf("intButtonXPlusDivision %d = intButtonXPlus %d  /  256 \n\n", intButtonXPlusDivision, intButtonXPlus);
      buttonBorder[i][12] = intButtonXPlusRemainder;
      buttonBorder[i][13] = intButtonXPlusDivision;
      // Opcode 76 - text
      buttonText[i][12] = intButtonXPlusRemainder + (intButtonWidth / 2) - 6;
      buttonText[i][13] = intButtonXPlusDivision;
      // Opcode 70 - polygon fill.
      buttonPolyfill[i][12] = intButtonXPlusRemainder;
      buttonPolyfill[i][13] = intButtonXPlusDivision;
    }
    // The Y or vertical coordinate is calculated identical to the X.
    if (intButtonY < 256) {
      buttonBorder[i][14] = intButtonY;
      buttonBorder[i][15] = 0;
      // Opcode 76 - text
      buttonText[i][14] = intButtonY + (intButtonHeight / 2) + 6;
      buttonText[i][15] = 0;
      // Opcode 70 - polygon fill
      buttonPolyfill[i][14] = intButtonY;
      buttonPolyfill[i][15] = 0;
    }
    else {
      intButtonYRemainder = intButtonY % 255;
      intButtonYDivision = intButtonY / 255;
      buttonBorder[i][14] = intButtonYRemainder;
      buttonBorder[i][15] = intButtonYDivision;
      // Opcode 76 - text
      buttonText[i][14] = intButtonYRemainder + (intButtonHeight / 2) + 6;
      buttonText[i][15] = intButtonYDivision;
      // Opcode 70 - polygon fill
      buttonPolyfill[i][14] = intButtonYRemainder;
      buttonPolyfill[i][15] = intButtonYDivision;
    }
    //printf("low\nx buttonBorder[%d][12]: %d buttonBorder[%d][13]: %d\n", i, buttonBorder[i][12], i, buttonBorder[i][13]);
    //printf("y buttonBorder[%d][14]: %d buttonBorder[%d][15]: %d\n\n", i, buttonBorder[i][14], i, buttonBorder[i][15]);
    // Calculates the X limit border for the '20' buttons using the first width 'intButtonWidth' or 'buttonBorder[1][16]'.
    // Mouse click input is defined in the while (1) loop and formatted
    // as a 2 byte overflow since 'read()' uses 'char[]'.
      // X [24] and [25]
      // Y [26] and [27]
    // if '[12] + width' is > 255, add overflow to '[13]'.
      // useful if you resize the initial window.
    // The logic is similar to the 2 byte for one int from above for 'buttonBorder[i][12]-[15]'.
    if ((buttonBorder[i][12] + intButtonWidth) > 255) {
      buttonBorderXDivision = (buttonBorder[i][12] + intButtonWidth) / 255;
      buttonBorderXRemainder = (buttonBorder[i][12] + intButtonWidth) % 255;
      buttonBorderX12 = buttonBorderXRemainder;
      buttonBorderX13 = buttonBorder[i][13] + buttonBorderXDivision;
    }
    else {
      buttonBorderX12 = buttonBorder[i][12] + intButtonWidth;
      buttonBorderX13 = buttonBorder[i][13];
      //printf("buttonBorderX12 %d = buttonBorder[%d][12] %d + intButtonWidth %d;\n", buttonBorderX12, i, buttonBorder[i][12], intButtonWidth);
    }
    buttonBorderXXYY[k] = buttonBorderX12;
    buttonBorderXXYY[k + 1] = buttonBorderX13;
    //printf("high\nx buttonBorderXXYY[%d]: %d buttonBorderXXYY[%d+1]: %d\n", k, buttonBorderXXYY[k], k, buttonBorderXXYY[k+1]);
    // Calculates the Y limit border for the '20' buttons using the dimensions plus the first height 'intButtonHeight' or 'buttonBorder[1][16]'.
    if ((buttonBorder[i][14] + intButtonHeight) > 255) {
      buttonBorderYDivision = (buttonBorder[i][14] + intButtonHeight) / 255;
      buttonBorderYRemainder = (buttonBorder[i][14] + intButtonHeight) % 255;
      buttonBorderY14 = buttonBorderYRemainder;
      buttonBorderY15 = buttonBorder[i][15] + buttonBorderYDivision;
    }
    else {
      buttonBorderY14 = buttonBorder[i][14] + intButtonHeight;
      buttonBorderY15 = buttonBorder[i][15];
    }
    buttonBorderXXYY[k + 2] = buttonBorderY14;
    buttonBorderXXYY[k + 3] = buttonBorderY15;
    //printf("y buttonBorderXXYY[%d+2]: %d buttonBorderXXYY[%d+3]: %d\n\n", k, buttonBorderXXYY[k+2], k, buttonBorderXXYY[k+3]);
    // Assign default values from 0-19 excluding 12-15 since those were previously calculated.
    buttonBorder[i][0] = 67;
    buttonBorder[i][1] = 0;
    buttonBorder[i][2] = 0b00000101;       // '5' Request length ( n / 4)
    buttonBorder[i][3] = 0;
    buttonBorder[i][4] = windowID.one;
    buttonBorder[i][5] = windowID.two;
    buttonBorder[i][6] = windowID.three;
    buttonBorder[i][7] = windowID.four;
    buttonBorder[i][8] = gcID.one;
    buttonBorder[i][9] = gcID.two;
    buttonBorder[i][10] = gcID.three;
    buttonBorder[i][11] = gcID.four;
    //              12
    //              13
    //              14
    //              15
    buttonBorder[i][16] = intButtonWidth;
    buttonBorder[i][17] = 0;
    buttonBorder[i][18] = intButtonHeight;
    buttonBorder[i][19] = 0;
    // Opcode 76 (imageText8) write text
    buttonText[i][0] = 74; // 76?
    buttonText[i][1] = 0;  // 1?
    buttonText[i][2] = 5;
    buttonText[i][3] = 0;
    buttonText[i][4] = windowID.one;
    buttonText[i][5] = windowID.two;
    buttonText[i][6] = windowID.three;
    buttonText[i][7] = windowID.four;
    buttonText[i][8] = gcID.one + gcIDTwo;
    buttonText[i][9] = gcID.two;
    buttonText[i][10] = gcID.three;
    buttonText[i][11] = gcID.four;
    //            12
    //            13
    //            14
    //            15
    buttonText[i][16] = 1;                    // length of the string
    buttonText[i][17] = 0;                    // horizontal shift between characters
    buttonText[i][18] = charButtonText[i-1];  // The text strings (STRING8).
    buttonText[i][19] = 0;
    // Opcode 70 'polybuttonPolyfill'
    buttonPolyfill[i][0] = 70;             // polyFillRectangle
    buttonPolyfill[i][1] = 0;
    buttonPolyfill[i][2] = 0b00000101;     // '5' Request length ( n / 4)
    buttonPolyfill[i][3] = 0;
    // Target Window ID
    buttonPolyfill[i][4] = windowID.one;
    buttonPolyfill[i][5] = windowID.two;
    buttonPolyfill[i][6] = windowID.three;
    buttonPolyfill[i][7] = windowID.four;
    buttonPolyfill[i][8] = gcID.one + gcIDFour;
    buttonPolyfill[i][9] = gcID.two;
    buttonPolyfill[i][10] = gcID.three;
    buttonPolyfill[i][11] = gcID.four;
    //                12
    //                13
    //                14
    //                15
    // Width
    buttonPolyfill[i][16] = intButtonWidth;
    buttonPolyfill[i][17] = 0;
    // Height
    buttonPolyfill[i][18] = intButtonHeight;
    buttonPolyfill[i][19] = 0;
    // Buttons 0 through 'buttonElement' space is incremented.
    // The last button space is from the edge of the window defined in Opcode 1.
    if (i < buttonElements) {
      intButtonXPlus = intButtonXPlus + buttonXSpace;
    }
    // Uses the remainder to start a new row based on 'buttonColumns'.
    if ((i % buttonColumns == 0) && (i != 0)) {
      //printf("\n\n");
      intButtonXPlus = intButtonX;
      intButtonY = intButtonY + buttonYSpace;
    }
    //printf("i: %d k: %d\n", i, k);
    //printf("i %d  intButtonXPlus %d  intButtonY %d\n", i, intButtonXPlus, intButtonY);
    i++;
  }

  /*
  // 5) Retains keyboard input from the window.
  unsigned char setInputFocus[12];
  setInputFocus[0] = 42;              // Opcode 42
  setInputFocus[1] = 0b00000001;      // Focus to new window.
  setInputFocus[2] = 0b00000011;      // Request length low byte: '3'
  setInputFocus[3] = 0;               // Request length high byte
  setInputFocus[4] = windowID.one;    // New window ID
  setInputFocus[5] = windowID.two;    //
  setInputFocus[6] = windowID.three;  //
  setInputFocus[7] = windowID.four;   //
  setInputFocus[8] = 0;               // Current time.
  setInputFocus[9] = 0;               //
  setInputFocus[10] = 0;              //
  setInputFocus[11] = 0;              //
  */

  // 15 bytes total (4 words)
  unsigned char polyPoint[16];
  polyPoint[0]  = 64;
  polyPoint[1]  = 0;
  polyPoint[2]  = 4;
  polyPoint[3]  = 0;

  polyPoint[4]  = windowID.one;
  polyPoint[5]  = windowID.two;
  polyPoint[6]  = windowID.three;
  polyPoint[7]  = windowID.four;

  polyPoint[8]  = gcID.one;
  polyPoint[9]  = gcID.two;
  polyPoint[10] = gcID.three;
  polyPoint[11] = gcID.four;
  // 12-15 are the coordinates calculated later.

  // 4) 'write()' the 'createWindow' socket request.
  int sock = 3;
  int windowWrite = write(sock, createWindowBuffer, sizeof(createWindowBuffer));

  // 4) 'write()' the 'changeWindowAttributes'.
  int changeWindowWrite = write(sock, changeWindowAttributes, sizeof(changeWindowAttributes));

  // suggested to combine the two opcode 2 but didnt work
  // 4) 'write()' 'changeWindowAttributes' to disable window manager with 'CWOverrideRedirect'.
  //int overrideWrite = write(sock, overrideRedirect, sizeof(overrideRedirect));

  // 4) 'write()' the 'getGeometry' socket request to avoid hanging program.
  int geometryWrite = write(sock, getGeometry, sizeof(getGeometry));

  unsigned char geometryRead[32];
  int intGeometryRead = read(sock, geometryRead, sizeof(geometryRead));
  printf("intGeometryRead: %d  geometryRead[0]: %d\n", intGeometryRead, geometryRead[0]);

  // 4) 55 'createGC' - change the polygon border color.
  int createGCWrite = write(sock, createGC, sizeof(createGC));
  // 4) 55 'createGCrectangle' - change the polygon fill color.
  int createGCRectangleWrite = write(sock, createGCrectangle, sizeof(createGCrectangle));
  // 4) 55 'createGCtextPolyfill' - change the text input window polygon fill color.
  int createGCtextPolyfillWrite = write(sock, createGCtextPolyfill, sizeof(createGCtextPolyfill));
  // 4) 55 'createGCHover' - change the button polygon fill color.
  int createGCHoverWrite = write(sock, createGCHover, sizeof(createGCHover));
  // 4) 45 'buttonFont' -> 55 'buttonGCID' font size 20 or color.
  int buttonFontWrite = write(sock, buttonFont, sizeof(buttonFont));
  int buttonGCIDWrite = write(sock, buttonGCID, sizeof(buttonGCID));
  // 4) 45 'buttonFont' -> 55 'buttonGCID' font size 10 or color.
  int sizeTenFontWrite = write(sock, sizeTenFont, sizeof(sizeTenFont));
  int sizeTenFontGCIDWrite = write(sock, sizeTenFontGCID, sizeof(sizeTenFontGCID));

  // The success packet "'geometryRead[0]': '1'" is sent back after the 'geometryWrite' instead
  // of the 'mapWindowBuffer'. 20260824.
  //int intGeometryRead = read(sock, geometryRead, sizeof(geometryRead));
  //printf("intGeometryRead: %d  geometryRead[0]: %d\n", intGeometryRead, geometryRead[0]);

  // 5) 'write()' the 'mapWindowBuffer' socket request to view the window.
  int intMapWindow = write(sock, mapWindowBuffer, sizeof(mapWindowBuffer)); // 8

  //////////////
  // 5) 'write()' the 'setInputFocus' to retain keyboard input when the window
  // window manager is disabled.
  //int inputFocus = write(sock, setInputFocus, sizeof(setInputFocus));
  //unsigned char setInputFocusRead[32];
  //int intSetInputFocusRead = read(sock, setInputFocusRead, sizeof(setInputFocusRead));
  //////////////

  // The internet said not to use any iterations in the mouse and keyboard input stream.
  // Other windows clear the rectangles when dragged over and this 'write()' loop is
  // copied in the feedback loop.
  unsigned char mapRead[32];
  //int intMapRead; // = read(sock, mapRead, sizeof(mapRead));
  // This was in a while (1) loop before, there might be cases when the second
  // 'read()' [0] is not '12' but the third one is.

  int intMapRead;
  i = 0;
  while (i < 10) {
    intMapRead = read(sock, mapRead, sizeof(mapRead));
    if (mapRead[0] == 12) {
      break;
    }
    i++;
  }
  //printf("mapRead[0] %d\n", mapRead[0]);
  //numberButtons = 21
  //buttonBorder[i][j]
  int textBorderWrite;
  int borderRectangleWrite;
  int buttonTextWrite;
  int buttonPolyfillWrite;
  int textPolyfillWrite;
  int j = 0;
  // Opcode 67 button border and 76 button text.
  unsigned char subsetButtonBorder[buttonElements];
  unsigned char subsetButtonText[buttonElements];
  unsigned char subsetButtonPolyfill[buttonElements];
  i = 1;

  // Initial 20 button packet arrangement 'write()' when "mapRead[0] == 12'. Occured for no reason then stopped.
  //if (mapRead[0] == 12) {
  // Input and display fill.
  textPolyfillWrite = write(sock, textPolyfill, sizeof(textPolyfill));
  // Input and display border.
  textBorderWrite = write(sock, textBorder, sizeof(textBorder));
  printf("mapRead[0] == 12 drawing rectangles\n");
  // 6) 67 'borderRectangle' - rectangle outline.
  while (i < numberButtons) {
    j = 0;
    while (j < sizeof(subsetButtonBorder)) {
      subsetButtonPolyfill[j] = buttonPolyfill[i][j];
      subsetButtonBorder[j] = buttonBorder[i][j];
      subsetButtonText[j] = buttonText[i][j];
      //printf("subsetButtonBorder[%d][%d]:  %d\n", i, j, subsetButtonBorder[j]);
      j++;
    }
    //printf("\n");
    buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
    borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
    buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
    i++;
  }

  // Multiple character per button (only does x-coordinate since only first two buttons).
  int charMultiButtonTextWrite;
  // 'buttonText12XCountStart' is not incremented.
  signed char buttonText12XCountStart[3];
  buttonText12XCountStart[0] = -5;  // 2 char length starting X coordinate
  buttonText12XCountStart[1] = -10; // 3 char length
  buttonText12XCountStart[2] = -15; // 4 char length -> may have to remove and either change screen size 0.) (X3) or hard code '-15' in screen 1.) (X2)



/////////////////////////////
/////////////////////////////
// Doesn't work at 'eventCode == 6'
int buttonText12XStartCoordinate = 0;
int buttonText13XStartCoordinate = 0;



  // The space between characters.
  int buttonText12XIncrementor = 10; // 5
  // 'i' is the button 'buttonText[j][i]' and increments in the first iteration.
  i = 1;
  // Increments characters in 'charMultiButtonText'.
  j = 0;
  int charMultiButtonTextCheck = 0;
  while (i < 3) {
    // The first character's x coordinate based on the middle of the button 'buttonText[i][12]'.
    //                                    middle     +         i.e. -5
    //printf("  buttonText12XCountStart[i-1]  %d\n", buttonText12XCountStart[i-1]);
    buttonText12XStartCoordinate = buttonText[i][12] + buttonText12XCountStart[i-1];
    //printf("buttonText12XStartCoordinate: %d\n", buttonText12XStartCoordinate);
    while (j < sizeof(charMultiButtonText)) {
      // Button characters > 1 from 'charMultiButtonText[j]' use the ' ' (ascii 32) space character as a
      // seperator and the next button's first character is reset 'buttonText12XStartCoordinate'.
      if (charMultiButtonText[j] == ' ') {
        // Skips the ' ' space word delimiter.
        j++;
        break;
      }
      // X coordinate
      subsetButtonText[12] = buttonText12XStartCoordinate;
      subsetButtonText[13] = buttonText[i][13];
      // The first overflow.
      if (buttonText12XStartCoordinate > 255) {
        subsetButtonText[12] = buttonText12XStartCoordinate - 255;
        subsetButtonText[13] = 1;
      }
      // 'subsetButtonText[12]' remains i.e. '245-255' with 'subsetButtonText[13]' as '1' when
      // 'buttonText12XStartCoordinate' is being subtracted through adding a negative 'buttonText12XCountStart'.
                                      // why is it '10'? no idea
      else if ((subsetButtonText[12] >= (255-10)) && (subsetButtonText[13] == 1) ) {
        subsetButtonText[12] = buttonText12XStartCoordinate;
        subsetButtonText[13] = 0;
      }
      //printf("subsetButtonText[12]: %d  subsetButtonText[13]: %d\n", subsetButtonText[12], subsetButtonText[13]);
      //printf("charMultiButtonText[%d][%d]:  %c\n", i, j, charMultiButtonText[j]);
      // Y coordinate
      subsetButtonText[14] = buttonText[i][14];
      subsetButtonText[15] = buttonText[i][15];
      // Incrementing character in 'charMultiButtonText' and 'write()' to the window.
      subsetButtonText[18] = charMultiButtonText[j];
      charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
      // Incrementing the low X coordinate with 'buttonText12XIncrementor'.
      //                                     previous  middle     +     5
      buttonText12XStartCoordinate = buttonText12XStartCoordinate + buttonText12XIncrementor; // 5
      j++;
    }
    //printf("  new button\n");
    i++;
  }
/////////////////////////////
/////////////////////////////


  /////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
  /////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

  // todo 5) 70 'write()' the 'polyFillRectangle' to draw a button without a border.
  //int fillRectangleWrite = write(sock, fillRectangle, sizeof(fillRectangle));
  //}

  // Step 6) Continuous loop requesting user input with 'read()'.
  // The first char[] used in: read(sock, responseWindowInput, 32);
  // every loop iteration to return input.
  unsigned char responseWindowInput[32];
  // Holds the size of the previous char[].
  int changeWindowInput;
  int eventCode;

  // 'eventCode == 2' - accepts keyboard input.
  int keyInput;
  // 'eventCode == 4' - accepts mouse clicks and uses the button boundaries to return
  // the calculator's button input.
  int button;
  int mouseX;
  int mouseY;
  int error;

  // 'eventCode == 12' - a different window covered the content, redraw the graphics.
  int x2LowCheck;
  int x1LowCheck;
  int y2LowCheck;
  int y1LowCheck;
  int x2HighCheck;
  int x1HighCheck;
  int y2HighCheck;
  int y1HighCheck;

  // 'eventCode == 22' - screen was resized, resize the buttons and (todo 'write()')

  /////////////////////todo
  //int responseWindowLowWidth = ; // x1 width of the window;
  //int responseWindowHighWidth = ; // x2 width of the window;

  int windowLowWidthTwo = 234;  // Maximum screen width.
  int windowHighWidthTwo = 6;
  int windowLowWidthOne = 250;  // Scientific button arrangement width.
  int windowHighWidthOne = 2;

  int windowLowHeightTwo = 34;  // Maximum screen height.
  int windowHighHeightTwo = 4;
  int windowLowHeightOne = 10;  // Scientific height.
  int windowHighHeightOne = 2;

  // int windowLowWidth = 74;   // Defined at the begining of 'drawWindow()'.
  // int windowHighWidth = 1;
  // int windowLowHeight = 184; // Height of the window.
  // int windowHighHeight = 1;

  // Used in 'eventcode == 22' to resize and rearrange the buttons when the
  // screen is resized using the same comparison if/else as 'eventCode == 4'
  // that returns mouse input and uses 2+ char elements to represent a larger int.

  int screenCheckZero = 1;     // Used in the initial graphic packet and mouse click feedback.
  int screenCheckOne = 0;      // not used for button graphic packets, only mouse click feedback.
  int screenCheckTwo = 0;

  int screenCheckWidthZero = 0;
  int screenCheckWidthOne = 0;
  int screenCheckWidthTwo = 0;

  int windowCheck = 0;

  // Clear the screen.
  int clearAreaWrite;
  unsigned char clearArea[16];
  clearArea[0] = 61;
  clearArea[1] = 0;
  clearArea[2] = 4;
  clearArea[3] = 0;
  clearArea[4] = windowID.one;
  clearArea[5] = windowID.two;
  clearArea[6] = windowID.three;
  clearArea[7] = windowID.four;
  // clearArea[8] - [15] set when 'eventCode == 22'.

  unsigned char buttonBorderXXYYOne[160];            // 4 (k, k+1, k+2, etc.) measurements X 40 'numberButtons'.
  unsigned char buttonBorderOne[41][buttonElements]; // 40 buttons + 1.
  unsigned char buttonPolyfillOne[41][buttonElements];

  // Convert decimal to binary 'int' and use the 'bit shifting shortcut' to find the width divided by the
  // number of button columns (4) ignoring the remainders. Has to be powers of '2'. Time complexity is O(1).
  int currentWidthLowHigh;
  int intButtonColumnWidth;
  int currentHeightLowHigh;
  struct threeInt intBinaryWidthLowHigh;
  char *charBinaryWidthLowHigh;
  char *charBinaryHeightLowHigh;
  // 'maxBinaryLength' is used in "binaryChar.c" 'binaryAddition()' -> this is declared in 'main.c'
  int maxBinaryLength = 17;
  int digitRemove;
  int dividedLength;
  int m;
  int p;
  int buttonColumnsTwoPower;
  // char charBinaryButtonColumnsWidthLow[maxBinaryLength]; <- reset in the nested loop.
  int intBinaryButtonColumnsWidthLowHigh;
  int currentWindowWidthHigh;
  int currentWindowHeightHigh;
  int buttonRows;

  int rowHeightLowHigh;
  int columnWidthLowHigh;
int columnReduce = 30;

  int buttonText1213;
  int buttonText1415;

  int charMultiButtonOneTextWrite;
  int buttonTextOne12XStartCoordinate = 0;
int buttonTextOne13XStartCoordinate = 0;
  // The space between button characters.
  int buttonTextOne12XIncrementor = 10; // 5
  int charMultiButtonTextOneCheck = 0;
  // Hover +- '8' button text.
  int previousJ = 0;
  int buttonText12XCountStartIterator;
  int ii;
  int iii;
  int iv;
  int n;
  int nn;
  int previousCoordinateIterator;

  // // 'write()' the 'keyInput' to the user input window using
  // The initial user input window text '0'
  int keyInputX11;
  char *charKeyInput = malloc(255 * sizeof(char));
  charKeyInput[0] = '0';
  charKeyInput[1] = '\0';

  char *answer;
  int logCheck;
  struct threeInt userInputAnswer;
  struct threeInt userInputTime;

  int previousKeyInputX11 = 0;
  int answerLength;
  struct threeInt keyInputAnswer;
  int buttonPressCheck = 0;
  // Variables for the calculations.
  int intKeyInputIterator = 0;
  // Text for the input and output window.
  unsigned char keyInputText[20];
  // Opcode 76 (imageText8) write text
  keyInputText[0] = 74; // 76?
  keyInputText[1] = 0;  // 1?
  keyInputText[2] = 5;
  keyInputText[3] = 0;
  keyInputText[4] = windowID.one;
  keyInputText[5] = windowID.two;
  keyInputText[6] = windowID.three;
  keyInputText[7] = windowID.four;
  keyInputText[8] = gcID.one + gcIDTwo;
  keyInputText[9] = gcID.two;
  keyInputText[10] = gcID.three;
  keyInputText[11] = gcID.four;
  //printf("keyInputText[12]: %d  keyInputText[13]: %d\n", textBorder[12] - 15 + textBorder[16], textBorder[13] + textBorder[17]);
  keyInputText[12] = 9;    // X
  keyInputText[13] = 1;
  keyInputText[14] = textBorder[14] + 55; // + 22.5; // Y
  keyInputText[15] = textBorder[15];
  keyInputText[16] = 1;                    // length of the string
  keyInputText[17] = 0;                    // horizontal shift between characters
  keyInputText[18] = charKeyInput[0];  // The text strings (STRING8).
  keyInputText[19] = 0;

  // Extend the text input window to the full width.
  int keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
  int previousKeyStart = 0;
  int charSkip = 1;

  int previousKeyInput12 = 0;
  int previousKeyInput13 = 0;

  // Text input history window
  int answerIterator = 0;
  // Length of 'charKeyInputAnswer' and 'keyInputAnswerLength'.
  // It is incremented by itself when the size of 'charKeyInputAnswer' is reached via 'charKeyInputAnswerLength'.
  int previousCharKeyInputAnswerLength = 255;
  // Total length of the expression and answer.
  int charKeyInputAnswerLength = 0;
  // Holds the input expression and answer of unknown size.
  char charKeyInputAnswer[previousCharKeyInputAnswerLength];
  // Holds the length of each input expression for access.
  char keyInputAnswerLength[previousCharKeyInputAnswerLength];

  // Text for the input and output window.
  // Also used as the 'h' in the history button.
  unsigned char historyText[20];
  // Opcode 76 (imageText8) write text
  historyText[0] = 74; // 76?
  historyText[1] = 0;  // 1?
  historyText[2] = 5;
  historyText[3] = 0;
  historyText[4] = windowID.one;
  historyText[5] = windowID.two;
  historyText[6] = windowID.three;
  historyText[7] = windowID.four;

  historyText[8] = gcID.one + gcIDTwo;
  historyText[9] = gcID.two;
  historyText[10] = gcID.three;
  historyText[11] = gcID.four;

  // History/no history button.
  // History button border.
  char historyButton[20];
  historyButton[0] = subsetButtonBorder[0];
  historyButton[1] = subsetButtonBorder[1];
  historyButton[2] = subsetButtonBorder[2];
  historyButton[3] = subsetButtonBorder[3];
  historyButton[4] = subsetButtonBorder[4];
  historyButton[5] = subsetButtonBorder[5];
  historyButton[6] = subsetButtonBorder[6];
  historyButton[7] = subsetButtonBorder[7];
  historyButton[8] = subsetButtonBorder[8];
  historyButton[9] = subsetButtonBorder[9];
  historyButton[10] = subsetButtonBorder[10];
  historyButton[11] = subsetButtonBorder[11];
  // XY coordinates.
  historyButton[12] = buttonBorder[1][12] - 35;
  historyButton[13] = buttonBorder[1][13];
  historyButton[14] = buttonBorder[1][14] + 12.5;
  historyButton[15] = buttonBorder[1][15];
  // Height and width.
  historyButton[16] = 25;
  historyButton[17] = 0;
  historyButton[18] = 25;
  historyButton[19] = 0;
  // 'write()' after the button's polygon background.

  // History button background fill.
  char historyButtonPolyfill[20];
  historyButtonPolyfill[0] = subsetButtonPolyfill[0];
  historyButtonPolyfill[1] = subsetButtonPolyfill[1];
  historyButtonPolyfill[2] = subsetButtonPolyfill[2];
  historyButtonPolyfill[3] = subsetButtonPolyfill[3];
  historyButtonPolyfill[4] = subsetButtonPolyfill[4];
  historyButtonPolyfill[5] = subsetButtonPolyfill[5];
  historyButtonPolyfill[6] = subsetButtonPolyfill[6];
  historyButtonPolyfill[7] = subsetButtonPolyfill[7];
  historyButtonPolyfill[8] = gcID.one + gcIDFour;
  historyButtonPolyfill[9] = subsetButtonPolyfill[9];
  historyButtonPolyfill[10] = subsetButtonPolyfill[10];
  historyButtonPolyfill[11] = subsetButtonPolyfill[11];
  historyButtonPolyfill[12] = historyButton[12];
  historyButtonPolyfill[13] = buttonPolyfill[1][13];
  historyButtonPolyfill[14] = historyButton[14];
  historyButtonPolyfill[15] = buttonPolyfill[1][15];
  historyButtonPolyfill[16] = 25;
  historyButtonPolyfill[17] = 0;
  historyButtonPolyfill[18] = 25;
  historyButtonPolyfill[19] = 0;

  int historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
  borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));

  // History symbol is a partial '0', arrow '^', and smaller 'h' for 'History'.
  // Turns into a keyboard symbol once clicked.
  int historyCheck = 1;

  // Arrow is drawn at the end of the loop.
  int polyLineWrite;
  unsigned char polyLine[24];
  polyLine[0]  = 65;
  polyLine[1]  = 0;
  polyLine[2]  = 6;
  polyLine[3]  = 0;
  polyLine[4]  = windowID.one;
  polyLine[5]  = windowID.two;
  polyLine[6]  = windowID.three;
  polyLine[7]  = windowID.four;
  polyLine[8]  = gcID.one;
  polyLine[9]  = gcID.two;
  polyLine[10] = gcID.three;
  polyLine[11] = gcID.four;

  // Parabolic upward arc 45 degrees:
  // y = peak_y + steepness * (x - center_x) * (x - center_x)
  // Cartesian square root:
  // y = center_y - sqrtf(r * r - (x - center_x) * (x - center_x))

  // Midpoint algorithm doesn't use 'sqrt()' or 'pi'.
  // Calculates the coordinates for one 45 degree arc and mirrors for the other 7.
  i = 0;      // x
  m = 10;     // radius
  j = m;      // y = R (radius)
  k = 1 - j;  // P = 1 - R
  int polyPointWrite;
  // The loop draws points 0-j at the same time for each 1/8 of the circle.
  // Offset centers the circle.
  int xOffset = 12;
  int yOffset = -7;

  while (i <= j) {
    // Visually starts drawing at the bottom of the circle since
    // screen coordinates 'y' are drawn upside down but it's the
    // top of the circle mathematically.
    if (k < 0) {
      k = k + ((2 * i) + 1);
    }
    else if (k >= 0) {
      j--;
      k = k + ((2 * (i - j)) + 1);
    }
    //printf("x %d  y %d  p %d\n", i, j, k);
    //printf("i %d\n", i);
    // They are numbered clockwise.
    // 1) (x, -y)
    polyPoint[12] = (historyButton[12] + xOffset) + i;
    polyPoint[13] = buttonText[1][13];
    polyPoint[14] = (buttonText[1][14] + yOffset) - j;
    polyPoint[15] = buttonText[1][15];
    polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
    // These two arcs are not skipped
    // 2) (y, -x)
    polyPoint[12] = (historyButton[12] + xOffset) + j;
    polyPoint[13] = buttonText[1][13];
    polyPoint[14] = (buttonText[1][14] + yOffset) - i;
    polyPoint[15] = buttonText[1][15];
    //polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
    // 3) (y, x)
    polyPoint[12] = (historyButton[12] + xOffset) + j;
    polyPoint[13] = buttonText[1][13];
    polyPoint[14] = (buttonText[1][14] + yOffset) + i;
    polyPoint[15] = buttonText[1][15];
    //polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));

    // 'write()' the arrow using the last coordinate of the third 1/8.
    if (i == j) {
      // First point.
      polyLine[12] = polyPoint[12] - 2;
      polyLine[13] = polyPoint[13];
      polyLine[14] = polyPoint[14] - 2;
      polyLine[15] = polyPoint[15];
      // Second point.
      polyLine[16] = polyPoint[12] + 1;
      polyLine[17] = polyPoint[13];
      polyLine[18] = polyPoint[14] - 5;
      polyLine[19] = polyPoint[15];
      // Third point.
      polyLine[20] = polyPoint[12] + 3;
      polyLine[21] = polyPoint[13];
      polyLine[22] = polyPoint[14] - 1;
      polyLine[23] = polyPoint[15];
      polyLineWrite = write(sock, polyLine, sizeof(polyLine));
    }

    // 4) (x, y)
    polyPoint[12] = (historyButton[12] + xOffset) + i;
    polyPoint[13] = buttonText[1][13];
    polyPoint[14] = (buttonText[1][14] + yOffset) + j;
    polyPoint[15] = buttonText[1][15];
    polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
    // 5) (-x, y)
    polyPoint[12] = (historyButton[12] + xOffset) - i;
    polyPoint[13] = buttonText[1][13];
    polyPoint[14] = (buttonText[1][14] + yOffset) + j;
    polyPoint[15] = buttonText[1][15];
    polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
    // 6) (-y, -x)
    polyPoint[12] = (historyButton[12] + xOffset) - j;
    polyPoint[13] = buttonText[1][13];
    polyPoint[14] = (buttonText[1][14] + yOffset) + i;
    polyPoint[15] = buttonText[1][15];
    polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
    // 7) (-y, -x)
    polyPoint[12] = (historyButton[12] + xOffset) - j;
    polyPoint[13] = buttonText[1][13];
    polyPoint[14] = (buttonText[1][14] + yOffset) - i;
    polyPoint[15] = buttonText[1][15];
    polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
    // 8) (-x, -y)
    polyPoint[12] = (historyButton[12] + xOffset) - i;
    polyPoint[13] = buttonText[1][13];
    polyPoint[14] = (buttonText[1][14] + yOffset) - j;
    polyPoint[15] = buttonText[1][15];
    polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
    i++;
  }

  // gcIDSeven; - smaller font.
  // 'write()' the 'h'.
  historyText[12] = historyButton[12] + 7;                   // X
  historyText[13] = historyButton[13];
  historyText[14] = historyButton[14] + 18;                   // + 22.5; // Y
  historyText[15] = historyButton[15];
  historyText[16] = 1;                                   // length of the string
  historyText[17] = 0;                                   // horizontal shift between characters
  historyText[18] = 'h';                                 // The text strings (STRING8).
  historyText[19] = 0;
  buttonTextWrite = write(sock, historyText, sizeof(historyText));

  // button 4 - 12
  //
  char historyWindow[20];
  historyWindow[0] = buttonPolyfill[4][0];
  historyWindow[1] = buttonPolyfill[4][1];
  historyWindow[2] = buttonPolyfill[4][2];
  historyWindow[3] = buttonPolyfill[4][3];
  historyWindow[4] = buttonPolyfill[4][4];
  historyWindow[5] = buttonPolyfill[4][5];
  historyWindow[6] = buttonPolyfill[4][6];
  historyWindow[7] = buttonPolyfill[4][7];
  historyWindow[8] = gcID.one + gcIDFive;
  historyWindow[9] = gcID.two;
  historyWindow[10] = gcID.three;
  historyWindow[11] = gcID.four;
  int historyWindowWrite;

  char historyWindowBorder[20];
  historyWindowBorder[0] = 67;
  historyWindowBorder[1] = 0;
  historyWindowBorder[2] = 0b00000101;       // '5' Request length ( n / 4)
  historyWindowBorder[3] = 0;
  historyWindowBorder[4] = windowID.one;
  historyWindowBorder[5] = windowID.two;
  historyWindowBorder[6] = windowID.three;
  historyWindowBorder[7] = windowID.four;
  historyWindowBorder[8] = gcID.one;
  historyWindowBorder[9] = gcID.two;
  historyWindowBorder[10] = gcID.three;
  historyWindowBorder[11] = gcID.four;
  int historyWindowBorderWrite;

  // Order of the button rewrite by column from right to left
  // when the history window slides out of view.
  char historyWindowButton[9];
  historyWindowButton[0] = 7;
  historyWindowButton[1] = 11;
  historyWindowButton[2] = 15;

  historyWindowButton[3] = 6;
  historyWindowButton[4] = 10;
  historyWindowButton[5] = 14;

  historyWindowButton[6] = 5;
  historyWindowButton[7] = 9;
  historyWindowButton[8] = 13;

  // History window scroll functionality.
  int previousNewM = 0;
  int scrollM = 0;
  int visibleCalculations = 0;
  int totalCalculations = 0;
  // Maximum calculations for char[255]: ~51 - char[] might be resized.
  int scrollButtonHeight = 0;

  // Scroll button.
  // scroll button border.
  char scrollButton[20];
  scrollButton[0] = subsetButtonBorder[0];
  scrollButton[1] = subsetButtonBorder[1];
  scrollButton[2] = subsetButtonBorder[2];
  scrollButton[3] = subsetButtonBorder[3];
  scrollButton[4] = subsetButtonBorder[4];
  scrollButton[5] = subsetButtonBorder[5];
  scrollButton[6] = subsetButtonBorder[6];
  scrollButton[7] = subsetButtonBorder[7];
  scrollButton[8] = subsetButtonBorder[8];
  scrollButton[9] = subsetButtonBorder[9];
  scrollButton[10] = subsetButtonBorder[10];
  scrollButton[11] = subsetButtonBorder[11];
  // XY coordinates.
  scrollButton[12] = buttonBorder[1][12] - 35;
  scrollButton[13] = buttonBorder[1][13];
  scrollButton[14] = buttonBorder[1][14] + 12.5;
  scrollButton[15] = buttonBorder[1][15];
  // Height and width.
  scrollButton[16] = 25;
  scrollButton[17] = 0;
  scrollButton[18] = 25;
  scrollButton[19] = 0;
  borderRectangleWrite = write(sock, scrollButton, sizeof(scrollButton));

  // Scroll button background fill.
  char scrollButtonPolyfill[20];
  scrollButtonPolyfill[0] = subsetButtonPolyfill[0];
  scrollButtonPolyfill[1] = subsetButtonPolyfill[1];
  scrollButtonPolyfill[2] = subsetButtonPolyfill[2];
  scrollButtonPolyfill[3] = subsetButtonPolyfill[3];
  scrollButtonPolyfill[4] = subsetButtonPolyfill[4];
  scrollButtonPolyfill[5] = subsetButtonPolyfill[5];
  scrollButtonPolyfill[6] = subsetButtonPolyfill[6];
  scrollButtonPolyfill[7] = subsetButtonPolyfill[7];
  scrollButtonPolyfill[8] = gcID.one + gcIDSix;
  scrollButtonPolyfill[9] = subsetButtonPolyfill[9];
  scrollButtonPolyfill[10] = subsetButtonPolyfill[10];
  scrollButtonPolyfill[11] = subsetButtonPolyfill[11];
  int scrollButtonPolyfillWrite;

  // Scroll button background fill.
  char scrollBackgroundPolyfill[20];
  scrollBackgroundPolyfill[0] = subsetButtonPolyfill[0];
  scrollBackgroundPolyfill[1] = subsetButtonPolyfill[1];
  scrollBackgroundPolyfill[2] = subsetButtonPolyfill[2];
  scrollBackgroundPolyfill[3] = subsetButtonPolyfill[3];
  scrollBackgroundPolyfill[4] = subsetButtonPolyfill[4];
  scrollBackgroundPolyfill[5] = subsetButtonPolyfill[5];
  scrollBackgroundPolyfill[6] = subsetButtonPolyfill[6];
  scrollBackgroundPolyfill[7] = subsetButtonPolyfill[7];
  scrollBackgroundPolyfill[8] = gcID.one + gcIDFour;
  scrollBackgroundPolyfill[9] = subsetButtonPolyfill[9];
  scrollBackgroundPolyfill[10] = subsetButtonPolyfill[10];
  scrollBackgroundPolyfill[11] = subsetButtonPolyfill[11];
  int scrollBackgroundPolyfillWrite;

  // Records when the scroll button is clicked in 'eventCode 4'.
  int scrollButtonRelease = 0;
  // Records when the background is clicked in 'eventCode 4'.
  int scrollBackground = 0;

// Tracks 'eventCode 4' y coordinates.
  int eventCodeFourY1 = 0;
  int eventCodeFourY2 = 0;

  // Overflow for the first scroll button y coordinate + height hover in eventCode 4.
  int scrollButtonHeightY1 = 0;
  int scrollButtonHeightY2 = 0;

  // Tracks event code 6 scroll button coordinates for click and drag.
  int eventCodeSixScroll14 = 0;
  int eventCodeSixScroll15 = 0;

  // If the 'historyCheck' is '0' ('historyWindow' is out), see if
  // the user clicks on a historical expression, slide 'historyWindow' in, and
  // 'write()' the previous expression on the screen.
  int amountHistoryButtons = 0; // scale with screen size.
  // Used in the loop and assumes C99 compiler.
  // char historyNumberButtons[amountHistoryButtons][8];
  // Clicked historical expression for 'eventCode == 4' used to find the
  // length and expression and write in the text input window.
  // Also used in 'eventCode == 6'.
  int historyM = 0;
  // 'historyJ' is used in 'eventCode == 6' to re 'write()' the text input window.
  int historyJ = 0;

  // Increments 'charKeyInput[]' when the history text button is pressed.
  // Used to 'write()' in the '= or !=' conditional after the 'eventCode' conditionals.
  int charKeyInputM = 0;

  // Clear history button background fill.
  char clearHistoryPolyfill[20];
  clearHistoryPolyfill[0] = subsetButtonPolyfill[0];
  clearHistoryPolyfill[1] = subsetButtonPolyfill[1];
  clearHistoryPolyfill[2] = subsetButtonPolyfill[2];
  clearHistoryPolyfill[3] = subsetButtonPolyfill[3];
  clearHistoryPolyfill[4] = subsetButtonPolyfill[4];
  clearHistoryPolyfill[5] = subsetButtonPolyfill[5];
  clearHistoryPolyfill[6] = subsetButtonPolyfill[6];
  clearHistoryPolyfill[7] = subsetButtonPolyfill[7];
  clearHistoryPolyfill[8] = gcID.one + gcIDFour;
  clearHistoryPolyfill[9] = subsetButtonPolyfill[9];
  clearHistoryPolyfill[10] = subsetButtonPolyfill[10];
  clearHistoryPolyfill[11] = subsetButtonPolyfill[11];
  int clearHistoryPolyfillWrite;

////

  if (geometryRead[0] == 1) {
    printf("Window created via raw sockets! Keep process alive to view.\n");
    //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    while (1) {
      // Used in 2 char elements representing a precise int in screen size '0.)'
      // responseWindowInput[0]; to route the intitial if/else.
      responseWindowInput[32];
      changeWindowInput = read(sock, responseWindowInput, 32);
      //printf("responseWindowInput[0]: %d\n", responseWindowInput[0]);
      eventCode = responseWindowInput[0];
      //printf("eventCode %d\n", eventCode);

      // 'eventCode' returns '5' or a leave notice where the mouse leaves the window and
      // occurs directly after most of the button press conditional 'eventCode == 6' is
      // skipped with 'continue' via a 'charSkip' int set when the text input window is full. 'charSkip' is set
      // at the end and is determined with 'charKeyInput[0]' coordinates. It's important that most of
      // 'eventCode == 4' is skipped but still checks if 'del' or 'c' clear button removes the 'charSkip' 'continue'.
      // 'eventCode == 5'
      //
      // 'charSkip = 0' is set in the text input window 'write()' when there's no more room.
      // They appear in 'eventCode == ...' 2, 4, 5, and 6. Sometimes '4' returns '5':
      //printf("eventCode %d  %d\n", eventCode, charSkip);

/////////////////////////////
/////////////////////////////
// There's another 'eventCode == 5' after '4' button click for the screen wheel background click/not click.
      if (eventCode == 5) {
        if (charSkip == 0) {
          continue;
        }
      }

/////////////////////////////
/////////////////////////////


      // Similar to a 'wait' function otherwise the 'sock()' continuously returns 'eventCode == 12'.
      if (windowCheck < 3) {
        windowCheck++;
      }
      //printf("windowCheck: %d\n", windowCheck);
      if (eventCode == 0) {
        // Prints the error packet.
        printf("Error: read sock: %d\n");
        error = 0;
        while (error < 32) {
          //printf("responseWindowInput[%d]: %d\n", error, responseWindowInput[error]);
          error++;
        }
      }
      // 'ExposureMask (Window needs to redraw)' defined in 'opcode 2' changeWindowAttributes.
      //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
      //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
      else if ((eventCode == 12 && windowCheck > 1) && (responseWindowInput[16] == 0 && responseWindowInput[17] == 0)) {
        printf("    eventCode 12\n");
        // Define the current X,Y, width, and height to 'write()' the 'clearArea' packet.
          // This is used in 'eventCode == 22' but for some reason spams 'eventCode == 12' in this conditional. Not sure if it draws polyRectangle
          // numbers over the existing pixel memory registers. 'responseWindowInput[16] == 0' ... n is specified as the 'count' of rectangle
          // quadrants from left to right in one definition of the 'read()' packet i.e.  'n ... 3, 2, 1, 0'. The maximum value might be '4'.
        // The first 'geometryRead' width and height is before the 'keyboard input' 'while' loop and has the original size.
        geometryWrite = write(sock, getGeometry, sizeof(getGeometry));
        geometryRead[32];
        intGeometryRead = read(sock, geometryRead, sizeof(geometryRead));
        //printf("low  responseWindowInput[20]: %d   high   responseWindowInput[21]: %d\n", responseWindowInput[20], responseWindowInput[21]);
        // With 'errorCode == 12' the 'write()' and 'read()' have to be repeated a second time since 'geometryRead' sometimes doesn't
        // return data. The first 'keyboardInput' loop is asynchronous and this 'write()' and 'read()' request is not hence the 'windowCheck'.
        // The 'errorCode' has a different 'responseWindowInput' than 'errorCode == 22' for window dimensions:
        //printf("low  responseWindowInput[12]: %d   high   responseWindowInput[13]: %d\n", responseWindowInput[12], responseWindowInput[13]);
        if (geometryRead[16] == 0 && geometryRead[17] == 0) {
          while (1) {
            geometryWrite = write(sock, getGeometry, sizeof(getGeometry));
            geometryRead[32];
            intGeometryRead = read(sock, geometryRead, sizeof(geometryRead));
            //printf("low  responseWindowInput[20]: %d   high   responseWindowInput[21]: %d\n", responseWindowInput[20], responseWindowInput[21]);
            // The loop succeeds within 1 or 2. Should probably use a 'iteration' counter.
            if (geometryRead[16] != 0 && geometryRead[17] != 0) {
              break;
            }
          }
        }
        // XY
        /*
        // 22
        clearArea[8] = responseWindowInput[8];
        clearArea[9] = responseWindowInput[9];
        clearArea[10] = responseWindowInput[10];
        clearArea[11] = responseWindowInput[11];

        clearArea[12] = responseWindowInput[12];
        clearArea[13] = responseWindowInput[13];
        clearArea[14] = responseWindowInput[14];
        clearArea[15] = responseWindowInput[15];
        */
        // 12
        clearArea[8] = geometryRead[12];
        clearArea[9] = geometryRead[13];
        clearArea[10] = geometryRead[14];
        clearArea[11] = geometryRead[15];
        clearArea[12] = geometryRead[16];
        clearArea[13] = geometryRead[17];
        clearArea[14] = geometryRead[18];
        clearArea[15] = geometryRead[19];
        // Clear the window with opcode 61.
        clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

        // screenCheckTwo = 0; // <- todo
        screenCheckOne = 0;    // <- not used for button graphic packets, only mouse click feedback.
        screenCheckZero = 0;   // <- used in both button graphics and mouse click feedback.

        screenCheckWidthZero = 0;
        screenCheckWidthOne = 0;
        screenCheckWidthTwo = 0;
        // Determines the screen size and button orientation. To reduce 8 int (8 * 4 bytes), nest the height conditionals in the width and repeat the entire
        // code block every time but that is overkill. The width splits based on 'responseWindowInput[20]' the '1-255' number when the
        // 'responseWindowInput[21]' '1-10' number is equal to 'windowHighWidthOne'.
        //printf("geometryRead[17]: %d == windowHighWidthOne:  %d\n", geometryRead[17], windowHighWidthOne);
        //printf("  geometryRead[16]: %d <= windowLowWidthOne:  %d\n", geometryRead[16], windowLowWidthOne);
        if (geometryRead[17] == windowHighWidthOne) {
          if (geometryRead[16] <= windowLowWidthOne) {
            screenCheckWidthZero = 1;
          }
          else if (geometryRead[16] > windowLowWidthOne) {
            screenCheckWidthOne = 1;
          }
        }
        else if (geometryRead[17] < windowHighWidthOne) {
          screenCheckWidthZero = 1;
        }
        else if (geometryRead[17] > windowHighWidthOne) {
          screenCheckWidthOne = 1;
        }
        else if (geometryRead[17] == windowHighWidthTwo) {
          screenCheckWidthTwo = 1;
        }
        //printf("eventCode 12  screenCheckWidthZero: %d\n", screenCheckWidthZero);
        //printf("  eventCode 12  screenCheckWidthOne: %d\n", screenCheckWidthOne);
        //printf("eventCode 12  screenCheckWidthTwo: %d\n", screenCheckWidthTwo);
        // Switch to 0.) screen
        if (screenCheckWidthZero == 1) {
          screenCheckZero = 1;
          //printf("screen 0\n");
          // Clear the window with opcode 61.
          //clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

          // Resize the buttons to 0.) with the same values.
          //buttonBorderXXYY[80];
          // size
          //intButtonX = 50;       // New row X
          intButtonXPlus = 50;   // First button X - is incremented with 'buttonXSpace' and reset each now row with 'intButtonX'
          intButtonY = 100;      // First button Y - is incremented with 'buttonYSpace' every 4 buttons with 'buttonColumns'
          //intButtonWidth = 50;   // First button width
          //intButtonHeight = 50;  // First button height
          numberButtons = 21;    // n - 1          - the number of buttons + 1 for the 'intButtonY' that increments every 4 buttons (the loop uses 'i < numberButtons' )
          buttonElements = 20;   //                - used in the packet 'buttonBorder[numberButtons][buttonElements]' and other functions:
          //buttonXSpace = 60;     // Space between buttons.
          //buttonYSpace = 60;
          buttonColumns = 4;
          // The screen size is the original arrangement with 20 buttons.
          //unsigned char buttonBorderXXYY[80];                           // 4 (k, k+1, k+2, etc.) measurements X 40 buttons
          //unsigned char buttonBorder[numberButtons][buttonElements];
          //unsigned char subsetButtonBorder[buttonElements];
          // One way is to convert with multiplication in a loop, add low and high values, and divide.
          // This way is hardcoded to avoid nested while loops.
          if (geometryRead[17] == 1) {
            currentWindowWidthHigh = 255;
          }
          else if (geometryRead[17] == 2) {
            currentWindowWidthHigh = 510;
          }
          else if (geometryRead[17] == 3) {
            currentWindowWidthHigh = 765;
          }
          else if (geometryRead[17] == 4) {
            currentWindowWidthHigh = 1020;
          }
          else if (geometryRead[17] == 5) {
            currentWindowWidthHigh = 1275;
          }
          else if (geometryRead[17] == 6) {
            currentWindowWidthHigh = 1530;
          }
          else if (geometryRead[17] == 7) {
            currentWindowWidthHigh = 1785;
          }
          else if (geometryRead[17] == 8) {
            currentWindowWidthHigh = 2040;
          }
          else if (geometryRead[17] == 9) {
            currentWindowWidthHigh = 2295;
          }
          //printf("currentWindowWidthHigh: %d\n", currentWindowWidthHigh);
          // todo you have to use the low and high
             // if the 'buttonColumns' is less than the width
          // Combined low and high width. Accounts for window edge to first button/last button to edge and space between inner buttons (n-1).
          currentWidthLowHigh = currentWindowWidthHigh + geometryRead[16] - (intButtonX * 2) - (10 * (buttonColumns-1) );          // geometryRead[17] + geometryRead[16]
          //printf("currentWindowWidthHigh  %d  +  geometryRead[16]  %d  currentWidthLowHigh  %d\n", currentWindowWidthHigh, geometryRead[16], currentWidthLowHigh);
          intBinaryWidthLowHigh = decimal2intBinary(currentWidthLowHigh, maxBinaryLength);
          charBinaryWidthLowHigh = intBinary2Char(intBinaryWidthLowHigh);
          if (geometryRead[16] > buttonColumns) {
            //printf("intBinaryWidthLow.two %d\n", intBinaryWidthLow.two);
            //printf("intBinaryWidthLow.one %d\n", intBinaryWidthLow.one); // length of the binary
            // 'buttonColumns' ^ 'buttonColumnsTwoPower <- exponents for use in the bit shifting shortcut division to ignore remainders.
            //                    buttonColumnsTwoPower = 1, 2, 3, 4, etc.
            // e.g. 2^1=2, 2^2=4, 2^3=8, ... n
            buttonColumnsTwoPower;
            if (buttonColumns == 2) {
              buttonColumnsTwoPower = 1;
            }
            else if (buttonColumns == 4) {
              buttonColumnsTwoPower = 2;
            }
            else if (buttonColumns == 8) {
              buttonColumnsTwoPower = 3;
            }
            else if (buttonColumns == 16) {
              buttonColumnsTwoPower = 4;
            }
            else if (buttonColumns == 32) {
              buttonColumnsTwoPower = 5;
            }
            else if (buttonColumns == 64) {
              buttonColumnsTwoPower = 6;
            }
            // 'm' is the length of the binary - 1
            m = intBinaryWidthLowHigh.one - 1;
            // 'digitRemove' is the number of digits to remove from the right side of the binary char[].
            digitRemove = 1;
            // 'dividedLength' is the new length of the divided number.
            dividedLength = m - buttonColumnsTwoPower;
            unsigned char charBinaryButtonColumnsWidthLowHigh[dividedLength];
            while (0 <= m) {
              //printf("digitRemove: %d   m: %d    buttonColumnsTwoPower: %d\n", digitRemove, m, buttonColumnsTwoPower);
              // Increment 'digitRemove' until it reaches the number of digits to remove.
              if (digitRemove < buttonColumnsTwoPower) {
                digitRemove++;
              }
              else if (m <= dividedLength) {
                // Set the remaining digits without the removed right bits.
                charBinaryButtonColumnsWidthLowHigh[m] = charBinaryWidthLowHigh[m];
                //printf("charBinaryWidthLow[%d]:  %c  charBinaryButtonColumnsWidthLow[%d]:  %c\n", m, charBinaryWidthLow[m], m, charBinaryButtonColumnsWidthLow[m]);
              }
              m--;
            }
              //printf("geometryRead[16] %d  /  buttonColumns: %d  =  %d\n", geometryRead[16], buttonColumns, (geometryRead[16] / buttonColumns));
            //printf("charBinaryWidthLow: %s  charBinaryButtonColumnsWidthLow: %s\n", charBinaryWidthLow, charBinaryButtonColumnsWidthLow);
            //printf("\n");
            // Existing function uses 'C' built-in multiplication loop in an 'exponents()' function from "arithmaticSteps.c".
              // 20260921 Previous 'binary2Decimal' function used 'free()' at the end.
            intBinaryButtonColumnsWidthLowHigh = binary2Decimal(charBinaryButtonColumnsWidthLowHigh, (dividedLength + 1));
              //printf("intBinaryButtonColumnsWidthLowHigh: %d  =  charBinaryButtonColumnsWidthLowHigh: %s\n", intBinaryButtonColumnsWidthLowHigh, charBinaryButtonColumnsWidthLowHigh);
            // Calculate the height.
            if (geometryRead[19] == 1) {
              currentWindowHeightHigh = 255;
            }
            else if (geometryRead[19] == 2) {
              currentWindowHeightHigh = 510;
            }
            else if (geometryRead[19] == 3) {
              currentWindowHeightHigh = 765;
            }
            else if (geometryRead[19] == 4) {
              currentWindowHeightHigh = 1020;
            }
            else if (geometryRead[19] == 5) {
              currentWindowHeightHigh = 1275;
            }
            else if (geometryRead[19] == 6) {
              currentWindowHeightHigh = 1530;
            }
            else if (geometryRead[19] == 7) {
              currentWindowHeightHigh = 1785;
            }
            else if (geometryRead[19] == 8) {
              currentWindowHeightHigh = 2040;
            }
            else if (geometryRead[19] == 9) {
              currentWindowHeightHigh = 2295;
            }
            //printf("currentWindowHeightHigh: %d\n", currentWindowHeightHigh);
            // Combined low and high width. Accounts for window edge to top button button to edge, space above/below inner buttons (n-1) and bottom edge.
                                                               //  textBorder[18] = 30; + 60 <= the buttonYSpace
            currentHeightLowHigh = currentWindowHeightHigh + geometryRead[18] - 90 - (10 * (buttonRows-1) - 50);          // geometryRead[19] + geometryRead[18]
            //printf("currentWindowHeightHigh  %d  +  geometryRead[18]  = %d  currentHeightLowHigh  %d\n", currentWindowHeightHigh, geometryRead[18], currentHeightLowHigh);
            rowHeightLowHigh = 0;
            if (buttonRows == 5) {
              // Rounds 'currentHeightLowHigh' down to multiples of 50. 'rowHeightLowHigh' is incremented by 'm' + 'p' or '2 + 1':
              // currentHeightLowHigh =  50 / 5 = 10    25 / 5 =  5    2 / 2 = 1
                                     // 100 / 5 = 20    50 / 5 = 10    4 / 2 = 2
                                     // 150 / 5 = 30                   6 / 2 = 3
                                     // 200 / 5 = 40
                                     // 250 / 5 = 50
              // Not a complete answer since it doesn't use division.
               // currentHeightLowHigh
              //m = 75;
              //int p = 25;
              m = 75;
              p = 25;
              while (m < 2295) {
                //printf("m + 5: %d  rowHeightLowHigh: %d\n", m+p, rowHeightLowHigh);
                if ( (currentHeightLowHigh < (p + m)) && (currentHeightLowHigh >= (0 + m)) ) {
                  currentHeightLowHigh = m;
                  break;
                }
                rowHeightLowHigh = rowHeightLowHigh + 5;  // '5' is the button height's incrementor.
                m = m + p;
              }
              //rowHeightLowHigh = rowHeightLowHigh - 5;
              //printf("currentHeightLowHigh: %d  rowHeightLowHigh: %d\n\n", currentHeightLowHigh, rowHeightLowHigh);
            }
            // 'rowHeightLowHigh' remains the same (50 in the example) if below the first button's starting 'intButtonX' coordinate.
            if (rowHeightLowHigh < intButtonX) {
              rowHeightLowHigh = intButtonX;
            }
            //intButtonXPlus = 50;   // First button X - is incremented with 'buttonXSpace' and reset each now row with 'intButtonX'
            intButtonWidth = intBinaryButtonColumnsWidthLowHigh;   // First button width
            intButtonHeight = rowHeightLowHigh; //intBinaryButtonRowsHeightLowHigh;  // First button height
            buttonXSpace = intBinaryButtonColumnsWidthLowHigh + 10;     // Space between buttons.
            // '10' is the space between buttons and includes the height of the button for 'buttonYSpace'.
            buttonYSpace = rowHeightLowHigh + 10; //intBinaryButtonRowsHeightLowHigh + 10;
          }
          i = 1;
          k = 0;
          // 4 * 20 elements since its 2 bytes for 'X' and 2 for 'Y'.
          while (i < numberButtons) {
            // 'k' is used to increment elements for 'buttonBorderXXYY[0] - [79]'.
            k = (i - 1) * 4;
            // Accounts for overflow since unsigned char range is 0-255.
            // Each int coordinate is represented with two sequential bytes in the char[].
            // The X or horizontal coordinate.
///////////////////////////
// minor todo: apply this
// method to the height.
            intButtonXPlusLow = intButtonXPlus;
            if (intButtonXPlus < 256) {
              intButtonXPlusLow = intButtonXPlus;
              intButtonXPlusHigh = 0;
            }
            else if (intButtonXPlus > 255 && intButtonXPlus < 511) {
              intButtonXPlusLow = intButtonXPlus - 255;
              intButtonXPlusHigh = 1;
            }
            else if (intButtonXPlus > 510 && intButtonXPlus < 766) {
              intButtonXPlusLow = intButtonXPlus - 510;
              intButtonXPlusHigh = 2;
            }
            // Opcode '67' - button polyline
            buttonBorder[i][12] = intButtonXPlusLow;
            buttonBorder[i][13] = intButtonXPlusHigh;
            // Opcode '70' - button polygon
            buttonPolyfill[i][12] = intButtonXPlusLow;
            buttonPolyfill[i][13] = intButtonXPlusHigh;
            /////
            // Opcode 76 - button text - division is a power of two and avoids a nested loop.
            // overflow for 'screenSizeOne'.
            buttonText1213 = intButtonXPlus + (intButtonWidth / 2) - 6;
            if (buttonText1213 < 256) {
              buttonText[i][12] = buttonText1213;
              buttonText[i][13] = 0;
            }
            else if (buttonText1213 > 255 && buttonText1213 < 511) {
              buttonText[i][12] = buttonText1213 - 255;
              buttonText[i][13] = 1;
            }
            else if (buttonText1213 > 510 && buttonText1213 < 766) {
              buttonText[i][12] = buttonText1213 - 510;
              buttonText[i][13] = 2;
            }
            // Calculates the X limit border for the '20' buttons using the first width 'intButtonWidth' or 'buttonBorder[1][16]'.
            // Mouse click input is defined in the while (1) loop and formatted
            // as a 2 byte overflow since 'read()' uses 'char[]'.
// overflow for 'screenSizeOne'
            if ((intButtonXPlus + intButtonWidth) < 256) {
              buttonBorderXXYY[k] = intButtonXPlus + intButtonWidth;
              buttonBorderXXYY[k + 1] = 0;
            }
            else if ((intButtonXPlus + intButtonWidth) > 255 && (intButtonXPlus + intButtonWidth) < 511) {
              buttonBorderXXYY[k] = (intButtonXPlus + intButtonWidth) - 255;
              buttonBorderXXYY[k + 1] = 1;
            }
            else if ((intButtonXPlus + intButtonWidth) > 510 && (intButtonXPlus + intButtonWidth) < 766) {
              buttonBorderXXYY[k] = (intButtonXPlus + intButtonWidth) - 510;
              buttonBorderXXYY[k + 1] = 2;
            }

/////
            // The Y or vertical coordinate is calculated identical to the X.
            if (intButtonY < 256) {
              // Opcode 67 - button polyline.
              buttonBorder[i][14] = intButtonY;
              buttonBorder[i][15] = 0;
              // Opcode 70 - button polygon fill.
              buttonPolyfill[i][14] = intButtonY;
              buttonPolyfill[i][15] = 0;
              // Opcode 76 - button text. Overflow since it's adding half the length of the 'intButtonHeight'.
              buttonText1415 = intButtonY + (intButtonHeight / 2) + 6;
              if (buttonText1415 > 255) {
                buttonText[i][14] = buttonText1415 - 255;
                buttonText[i][15] = 1;
              }
              else {
                buttonText[i][14] = buttonText1415;
                buttonText[i][15] = 0;
              }
            }
            else {
              intButtonYRemainder = intButtonY % 256;
              intButtonYDivision = intButtonY / 256;
              // Opcode 67 - button polyline.
              buttonBorder[i][14] = intButtonYRemainder;
              buttonBorder[i][15] = intButtonYDivision;
              // Opcode 70 - button polygon fill.
              buttonPolyfill[i][14] = intButtonYRemainder;
              buttonPolyfill[i][15] = intButtonYDivision;
              // Opcode 76 - button text. Overflow since it's adding half the length of the 'intButtonHeight'.
              buttonText1415 = intButtonYRemainder + (intButtonHeight / 2) + 6;
              if (buttonText1415 > 255) {
                buttonText[i][14] = buttonText1415 - 255;
                buttonText[i][15] = intButtonYDivision + 1;
              }
              else {
                buttonText[i][14] = buttonText1415;
                buttonText[i][15] = intButtonYDivision;
              }
            }
/////
            //printf("low\nx buttonBorder[%d][12]: %d buttonBorder[%d][13]: %d\n", i, buttonBorder[i][12], i, buttonBorder[i][13]);
            //printf("y buttonBorder[%d][14]: %d buttonBorder[%d][15]: %d\n\n", i, buttonBorder[i][14], i, buttonBorder[i][15]);

            //printf("high\nx buttonBorderXXYY[%d]: %d buttonBorderXXYY[%d+1]: %d\n", k, buttonBorderXXYY[k], k, buttonBorderXXYY[k+1]);
            // Calculates the Y limit border for the '20' buttons using the dimensions plus the first height 'intButtonHeight' or 'buttonBorder[1][16]'.
            if ((buttonBorder[i][14] + intButtonHeight) > 255) {
              buttonBorderYDivision = (buttonBorder[i][14] + intButtonHeight) / 255;
              buttonBorderYRemainder = (buttonBorder[i][14] + intButtonHeight) % 255;
              buttonBorderY14 = buttonBorderYRemainder;
              buttonBorderY15 = buttonBorder[i][15] + buttonBorderYDivision;
            }
            else {
              buttonBorderY14 = buttonBorder[i][14] + intButtonHeight;
              buttonBorderY15 = buttonBorder[i][15];
            }
            buttonBorderXXYY[k + 2] = buttonBorderY14;
            buttonBorderXXYY[k + 3] = buttonBorderY15;
            //printf("y buttonBorderXXYY[%d+2]: %d buttonBorderXXYY[%d+3]: %d\n\n", k, buttonBorderXXYY[k+2], k, buttonBorderXXYY[k+3]);
            // Assign default values from 0-19 excluding 12-15 since those were previously calculated.
            // Opcode 67 button polyline.
            buttonBorder[i][0] = 67;
            buttonBorder[i][1] = 0;
            buttonBorder[i][2] = 0b00000101;       // '5' Request length ( n / 4)
            buttonBorder[i][3] = 0;
            buttonBorder[i][4] = windowID.one;
            buttonBorder[i][5] = windowID.two;
            buttonBorder[i][6] = windowID.three;
            buttonBorder[i][7] = windowID.four;
            buttonBorder[i][8] = gcID.one;
            buttonBorder[i][9] = gcID.two;
            buttonBorder[i][10] = gcID.three;
            buttonBorder[i][11] = gcID.four;
            //              12
            //              13
            //              14
            //              15
            buttonBorder[i][16] = intButtonWidth;
            buttonBorder[i][17] = 0;
            buttonBorder[i][18] = intButtonHeight;
            buttonBorder[i][19] = 0;
            // Opcode 70 button polygon fill.
            buttonPolyfill[i][0] = 70;             // polyFillRectangle
            buttonPolyfill[i][1] = 0;
            buttonPolyfill[i][2] = 0b00000101;     // '5' Request length ( n / 4)
            buttonPolyfill[i][3] = 0;
            // Target Window ID
            buttonPolyfill[i][4] = windowID.one;
            buttonPolyfill[i][5] = windowID.two;
            buttonPolyfill[i][6] = windowID.three;
            buttonPolyfill[i][7] = windowID.four;
            buttonPolyfill[i][8] = gcID.one + gcIDFour;
            buttonPolyfill[i][9] = gcID.two;
            buttonPolyfill[i][10] = gcID.three;
            buttonPolyfill[i][11] = gcID.four;
            //                12
            //                13
            //                14
            //                15
            // Width
            buttonPolyfill[i][16] = intButtonWidth;
            buttonPolyfill[i][17] = 0;
            // Height
            buttonPolyfill[i][18] = intButtonHeight;
            buttonPolyfill[i][19] = 0;

            // Buttons 0 through 'buttonElement' space is incremented.
            // The last button space is from the edge of the window defined in Opcode 1.
            if (i < buttonElements) {
              intButtonXPlus = intButtonXPlus + buttonXSpace;
            }
            // Uses the remainder to start a new row based on 'buttonColumns'.
            if ((i % buttonColumns == 0) && (i != 0)) {
              //printf("\n\n");
              intButtonXPlus = intButtonX;
              intButtonY = intButtonY + buttonYSpace;
            }
            //printf("i: %d k: %d\n", i, k);
            //printf("i %d  intButtonXPlus %d  intButtonY %d\n", i, intButtonXPlus, intButtonY);
            i++;
          }

          // 6) 70 polygon fill.
          textPolyfill[12] = intButtonX;
          textPolyfill[13] = 0;
          textPolyfill[14] = 10; //50;
          textPolyfill[15] = 0;
          // 6) 67 'borderRectangle' - rectangle outline.
          // Input and display box.
          textBorder[12] = intButtonX;      // x
          textBorder[13] = 0;
          // y - The 20 buttons row uses 'intButtonY' = 100
          textBorder[14] = 10; //50;
          textBorder[15] = 0;

          //windowLowWidth;      74
          //windowHighWidth;      1
          //intButtonColumnWidth = intButtonWidth * buttonColumns;

// printf("  textBorder\n");

          // textButtonLowWidth = (buttonXSpace * buttonColumns) - 10; // previously 'textButtonLowWidth * 30'
          // Width of the text input window for 'textPolyfill' and 'textBorder'.
          // 'intBinaryButtonColumnsWidthLowHigh' width of the button times 'buttonColumns' (4) number of button columns ...
          //   + width of one button space '10' times 'buttonColumns' ( - 1).
          textButtonLowPlus = (intBinaryButtonColumnsWidthLowHigh * buttonColumns) + (10 * (buttonColumns - 1));
          // Overflow to 'textButtonHighWidth' if the new padded sum exceeds 255.
          if (textButtonLowPlus < 256) {
            textButtonLowWidth = textButtonLowPlus;
            textButtonHighWidth = 0;
          }
          else if (textButtonLowPlus > 255 && textButtonLowPlus < 511) {
            textButtonLowWidth = textButtonLowPlus - 255;
            textButtonHighWidth = 1;
          }
          else if (textButtonLowPlus > 510 && textButtonLowPlus < 766) {
            textButtonLowWidth = textButtonLowPlus - 510;
            textButtonHighWidth = 2;
          }
          // ... todo overflow for screenSizeOne

          // Input and display fill.
          textPolyfill[16] = textButtonLowWidth;
          textPolyfill[17] = textButtonHighWidth;
          textPolyfillWrite = write(sock, textPolyfill, sizeof(textPolyfill));
          textBorder[16] = textButtonLowWidth;
          textBorder[17] = textButtonHighWidth;
          textBorderWrite = write(sock, textBorder, sizeof(textBorder));
  //printf("  right most  x %d\n", buttonBorder[20][12] + (buttonBorder[20][13] * 255) + buttonBorder[20][16] + (buttonBorder[20][17] * 255));
//printf("  new border %d\n", intButtonXPlusLow + (intButtonXPlusHigh * 255) + intButtonWidth);
  //printf("    textBorder  x %d\n", textBorder[12] + (textBorder[13] * 255) + textBorder[16] + (textBorder[17] * 255));

          // Button borders and button text with one character 'write()'.
          j = 0;
          i = 1;
          while (i < numberButtons) {
            j = 0;
            while (j < sizeof(subsetButtonBorder)) {
              // Opcode 67, 70, 76.
              subsetButtonBorder[j] = buttonBorder[i][j];
              subsetButtonPolyfill[j] = buttonPolyfill[i][j];
              subsetButtonText[j] = buttonText[i][j];
              //printf("subsetButtonText[j] %d      12\n", subsetButtonText[j]);
              //printf("subsetButtonBorder[%d][%d]: %d\n", i, j, subsetButtonBorder[j]);
              j++;
            }
            //printf("\n");
            // Opcode 67, 70, 76.
// eventCode 12
// screenCheckZero
            buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
            borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
            buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
            i++;
          }

/////////////////////////////
/////////////////////////////
          // Multiple characters for buttons 1 and 2 are written through resizing the x coordinate.
          buttonText12XStartCoordinate = 0;
          // The space between characters.
          buttonText12XIncrementor = 10; // 5
          // 'i' is the button 'buttonText[j][i]' and increments in the first iteration.
          i = 1;
          // Increments characters in 'charMultiButtonText'.
          j = 0;
          charMultiButtonTextCheck = 0;
          while (i < 3) {
            // The first character's x coordinate based on the middle of the button 'buttonText[i][12]'.
            //                                    middle     +         i.e. -5
            //printf("  buttonText12XCountStart[i-1]  %d\n", buttonText12XCountStart[i-1]);
            buttonText12XStartCoordinate = buttonText[i][12] + buttonText12XCountStart[i-1];
            buttonText13XStartCoordinate = buttonText[i][13];
            if (buttonText12XStartCoordinate < 0) {
              buttonText12XStartCoordinate = buttonText[i][12] + buttonText12XCountStart[i-1] + 255;
              buttonText13XStartCoordinate = buttonText[i][13] - 1;
            }
            //printf("buttonText12XStartCoordinate: %d\n", buttonText12XStartCoordinate);
            while (j < sizeof(charMultiButtonText)) {
              // Button characters > 1 from 'charMultiButtonText[j]' use the ' ' (ascii 32) space character as a
              // seperator and the next button's first character is reset 'buttonText12XStartCoordinate'.
              if (charMultiButtonText[j] == ' ') {
                // Skips the ' ' space word delimiter.
                j++;
                break;
              }
              //printf("  [%d] startCoord %d  %d\n", j, buttonText12XStartCoordinate, buttonText13XStartCoordinate);
              // X coordinate
              if (buttonText12XStartCoordinate < 256) {
                subsetButtonText[12] = buttonText12XStartCoordinate;
                subsetButtonText[13] = buttonText13XStartCoordinate;
              }
              else if (buttonText12XStartCoordinate > 255 && buttonText12XStartCoordinate < 511) {
                subsetButtonText[12] = buttonText12XStartCoordinate - 255;
                subsetButtonText[13] = buttonText13XStartCoordinate + 1;
              }
              // Y coordinate
              subsetButtonText[14] = buttonText[i][14];
              subsetButtonText[15] = buttonText[i][15];
              // Incrementing character in 'charMultiButtonText' and 'write()' to the window.
              subsetButtonText[18] = charMultiButtonText[j];
              charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
              // Incrementing the low X coordinate with 'buttonText12XIncrementor'.
              //                                     previous  middle     +     5
              buttonText12XStartCoordinate = buttonText12XStartCoordinate + buttonText12XIncrementor; // 5
              j++;
            }
            //printf("  new button\n");
            i++;
          }

/////////////////////////////
/////////////////////////////

//bookmark0 - eventCode12
          if (historyCheck == 1) {
            // Redefine the 'clearArea' opcode 61 packet to the current specifications.
            // XY coordinates.
            clearArea[8] = historyButton[12];
            clearArea[9] = historyButton[13];
            clearArea[10] = historyButton[14];
            clearArea[11] = historyButton[15];
            // Width and height.
            clearArea[12] = historyButton[16];
            clearArea[13] = historyButton[17];
            clearArea[14] = historyButton[18];
            clearArea[15] = historyButton[19];
            clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
            //printf("write the history button\n");

              //historyButtonPolyfill[8] = gcID.one + gcIDSix;
            historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
            borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));

            // Calculates the coordinates for one 45 degree arc and mirrors for the other 7.
            i = 0;      // x
            m = 10;     // radius
            j = m;      // y = R (radius)
            k = 1 - j;  // P = 1 - R
            // The loop draws points 0-j at the same time for each 1/8 of the circle.
            // Offset centers the circle.
            xOffset = 12;
            yOffset = 12;

            while (i <= j) {
              // Visually starts drawing at the bottom of the circle since
              // screen coordinates 'y' are drawn upside down but it's the
              // top of the circle mathematically.
              if (k < 0) {
                k = k + ((2 * i) + 1);
              }
              else if (k >= 0) {
                j--;
                k = k + ((2 * (i - j)) + 1);
              }
              //printf("x %d  y %d  p %d\n", i, j, k);
              //printf("i %d\n", i);
              // They are numbered clockwise.
              // 1) (x, -y)
              polyPoint[12] = (historyButton[12] + xOffset) + i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = historyButton[14] + yOffset - j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // These two arcs are not skipped
              // 2) (y, -x)
              polyPoint[12] = (historyButton[12] + xOffset) + j;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) - i;
              polyPoint[15] = historyButton[15];
              //polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 3) (y, x)
              polyPoint[12] = (historyButton[12] + xOffset) + j;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) + i;
              polyPoint[15] = historyButton[15];
              //polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));

              // 'write()' the arrow using the last coordinate of the third 1/8.
              if (i == j) {
                // First point.
                polyLine[12] = polyPoint[12] - 2;
                polyLine[13] = polyPoint[13];
                polyLine[14] = polyPoint[14] - 2;
                polyLine[15] = polyPoint[15];
                // Second point.
                polyLine[16] = polyPoint[12] + 1;
                polyLine[17] = polyPoint[13];
                polyLine[18] = polyPoint[14] - 5;
                polyLine[19] = polyPoint[15];
                // Third point.
                polyLine[20] = polyPoint[12] + 3;
                polyLine[21] = polyPoint[13];
                polyLine[22] = polyPoint[14] - 1;
                polyLine[23] = polyPoint[15];
                polyLineWrite = write(sock, polyLine, sizeof(polyLine));
              }

              // 4) (x, y)
              polyPoint[12] = (historyButton[12] + xOffset) + i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) + j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 5) (-x, y)
              polyPoint[12] = (historyButton[12] + xOffset) - i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) + j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 6) (-y, -x)
              polyPoint[12] = (historyButton[12] + xOffset) - j;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) + i;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 7) (-y, -x)
              polyPoint[12] = (historyButton[12] + xOffset) - j;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) - i;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 8) (-x, -y)
              polyPoint[12] = (historyButton[12] + xOffset) - i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) - j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              i++;
            }
            // gcIDSeven; - smaller font.
            // 'write()' the 'h'.
            historyText[12] = historyButton[12] + 7;                   // X
            historyText[13] = historyButton[13];
            historyText[14] = historyButton[14] + 18;                   // + 22.5; // Y
            historyText[15] = historyButton[15];
            historyText[16] = 1;                                   // length of the string
            historyText[17] = 0;                                   // horizontal shift between characters
            historyText[18] = 'h';                                 // The text strings (STRING8).
            historyText[19] = 0;
            buttonTextWrite = write(sock, historyText, sizeof(historyText));
          }
          else if (historyCheck == 0) {
            // Clear the previous button symbol.
            // XY coordinates.
            clearArea[8] = historyButton[12];
            clearArea[9] = historyButton[13];
            clearArea[10] = historyButton[14];
            clearArea[11] = historyButton[15];
            // Width and height.
            clearArea[12] = historyButton[16];
            clearArea[13] = historyButton[17];
            clearArea[14] = historyButton[18];
            clearArea[15] = historyButton[19];
            clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

              //historyButtonPolyfill[8] = gcID.one + gcIDSix;
            historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
            borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));

            // Calculates the coordinates for one 45 degree arc and mirrors for the other 7.
            i = 0;      // x
            m = 10;     // radius
            j = m;      // y = R (radius)
            k = 1 - j;  // P = 1 - R
            // The loop draws points 0-j at the same time for each 1/8 of the circle.
            // Offset centers the circle.

            xOffset = 12;
            yOffset = 12;

            while (i <= j) {
              // Visually starts drawing at the bottom of the circle since
              // screen coordinates 'y' are drawn upside down but it's the
              // top of the circle mathematically.
              if (k < 0) {
                k = k + ((2 * i) + 1);
              }
              else if (k >= 0) {
                j--;
                k = k + ((2 * (i - j)) + 1);
              }
              //printf("x %d  y %d  p %d\n", i, j, k);
              //printf("i %d\n", i);
              // The 1/8 arcs are numbered clockwise and
              // these arcs are skipped:
              //   2) (y, -x)
              //   3) (y, x)
              //   6) (-y, -x)
              //   7) (-y, -x)

              // 'write()' the horizontal lines using the first
              // point from 1-8 and 4-5. The third point is repeated
              // to reuse 'polyLine' char[] from the history button.
              if (i == 5) {
                // 1) (x, -y)
                // First point.
                polyLine[12] = (historyButton[12] + xOffset) + i;
                polyLine[13] = historyButton[13];
                polyLine[14] = (historyButton[14] + yOffset) - j;
                polyLine[15] = historyButton[15];
                // 8) (-x, -y)
                // Second point.
                polyLine[16] = (historyButton[12] + xOffset) - i;
                polyLine[17] = historyButton[13];
                polyLine[18] = (historyButton[14] + yOffset) - j;
                polyLine[19] = historyButton[15];
                // Third point.
                polyLine[20] = polyLine[16];
                polyLine[21] = polyLine[17];
                polyLine[22] = polyLine[18];
                polyLine[23] = polyLine[19];
                polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                // 4) (x, y)
                // First point.
                polyLine[12] = (historyButton[12] + xOffset) + i;
                polyLine[13] = historyButton[13];
                polyLine[14] = (historyButton[14] + yOffset) + j;
                polyLine[15] = historyButton[15];
                // 5) (-x, y)
                // Second point.
                polyLine[16] = (historyButton[12] + xOffset) - i;
                polyLine[17] = historyButton[13];
                polyLine[18] = (historyButton[14] + yOffset) + j;
                polyLine[19] = historyButton[15];
                // Third point.
                polyLine[20] = polyLine[16];
                polyLine[21] = polyLine[17];
                polyLine[22] = polyLine[18];
                polyLine[23] = polyLine[19];
                polyLineWrite = write(sock, polyLine, sizeof(polyLine));
              }
              // 'write()' the 1/8 corners for 1,4,5,8 and
              // vertical and horizontal lines.
              if (i > 4) {
                // 1) (x, -y)
                polyPoint[12] = (historyButton[12] + xOffset) + i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) - j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 1 and 4 right vertical line coordinate 'write()'.
                if (i == j) {
                  // First point.
                  polyLine[12] = polyPoint[12];
                  polyLine[13] = polyPoint[13];
                  polyLine[14] = polyPoint[14];
                  polyLine[15] = polyPoint[15];
                }
                // 4) (x, y)
                polyPoint[12] = (historyButton[12] + xOffset) + i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) + j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 1 and 4 right vertical line coordinate 'write()' uses the last coordinate.
                if (i == j) {
                  // Second point.
                  polyLine[16] = polyPoint[12];
                  polyLine[17] = polyPoint[13];
                  polyLine[18] = polyPoint[14];
                  polyLine[19] = polyPoint[15];
                  // Third point.
                  polyLine[20] = polyPoint[12];
                  polyLine[21] = polyPoint[13];
                  polyLine[22] = polyPoint[14];
                  polyLine[23] = polyPoint[15];
                  polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                }
                // 5) (-x, y)
                polyPoint[12] = (historyButton[12] + xOffset) - i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) + j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 5 and 8 left vertical line coordinate 'write()'.
                if (i == j) {
                  // First point.
                  polyLine[12] = polyPoint[12];
                  polyLine[13] = polyPoint[13];
                  polyLine[14] = polyPoint[14];
                  polyLine[15] = polyPoint[15];
                }
                // 8) (-x, -y)
                polyPoint[12] = (historyButton[12] + xOffset) - i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) - j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 5 and 8 left vertical line coordinate 'write()'.
                if (i == j) {
                  // Second point.
                  polyLine[16] = polyPoint[12];
                  polyLine[17] = polyPoint[13];
                  polyLine[18] = polyPoint[14];
                  polyLine[19] = polyPoint[15];
                  // Third point.
                  polyLine[20] = polyPoint[12];
                  polyLine[21] = polyPoint[13];
                  polyLine[22] = polyPoint[14];
                  polyLine[23] = polyPoint[15];
                  polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                }
              }
              i++;
            }

  /////////////

            // 'write()' the 'screen' and 'keyboard' for the button.
            // 'screen' first point.
            polyLine[12] = (historyButton[12] + xOffset) - 2;
            polyLine[13] = historyButton[13];
            polyLine[14] = (historyButton[14] + yOffset) - 5;
            polyLine[15] = historyButton[15];
            // 8) (-x, -y)
            // Second point.
            polyLine[16] = (historyButton[12] + xOffset) + 3;
            polyLine[17] = historyButton[13];
            polyLine[18] = (historyButton[14] + yOffset) - 5;
            polyLine[19] = historyButton[15];
            // Third point.
            polyLine[20] = polyLine[16];
            polyLine[21] = polyLine[17];
            polyLine[22] = polyLine[18];
            polyLine[23] = polyLine[19];
            polyLineWrite = write(sock, polyLine, sizeof(polyLine));
            i = 0;
            j = 0;
            while (i < 5) {
              // 'write()' the 'keyboard' for the button.
              //printf("i %d  j %d\n", i, j);
              // First point.
              polyLine[12] = (historyButton[12] + xOffset) + (i-1);
              polyLine[13] = historyButton[13];
              polyLine[14] = (historyButton[14] + yOffset) + (j-1); // -1;
              polyLine[15] = historyButton[15];
              // 8) (-x, -y)
              // Second point.
              polyLine[16] = (historyButton[12] + xOffset) + (i-1);
              polyLine[17] = historyButton[13];
              polyLine[18] = (historyButton[14] + yOffset) + j;
              polyLine[19] = historyButton[15];
              // Third point is repeated.
              polyLine[20] = polyLine[16];
              polyLine[21] = polyLine[17];
              polyLine[22] = polyLine[18];
              polyLine[23] = polyLine[19];
              polyLineWrite = write(sock, polyLine, sizeof(polyLine));
              // 'break' during after the second row 'write()'.
              if (i == 3 && j == 3) {
                break;
              }
              // Repeats the second row incrementing 'y' coordinate with 'j'.
              if (i == 3) {
                j = 3;
                i = 0;
              }
              // Increase 'i' or the 'x' coordiante.
              else {
                i++;
                i++;
                i++;
              }
            }
          }// Closes 'historyCheck == 0'

////////////////////
          // 'write()' 'charKeyInput' when the screen is reset.
          // Space between characters.
          j = 10;
          // The starting offset is subtracted from the coordinates for the first character and
          // is the number of characters in the array 'charKeyInput[intKeyInputIterator]' multiplied
          // by the space between characters 'j'.
          // If the only character is '0', there is more padding.
          if (intKeyInputIterator == 0 && charKeyInput[intKeyInputIterator] == '0') {
            k = (j * (intKeyInputIterator + 1));
          }
          // Otherwise the loop tries to 'write()' the null-terminator.
          else {
            k = (j * (intKeyInputIterator));
          }
          i = 0;
          while (charKeyInput[i] != '\0') {
            //printf("no overflow: %d\n", (textBorder[12] - 5 + textBorder[16] - k) + j);
            // Overflow for the x coordinate.
            // '-15' is an arbitrary number to make the text fit in the box.
            if ( ((textBorder[12] - 15 + textBorder[16] - k) + j ) > 255) {
              // (low X coordinate - 15 (padding) + low width + 'j' for space) - 255
              keyInputText[12] = ( (textBorder[12] - 15 + textBorder[16] - k) + j) - 255;
              // (high X coordiante + high width) + 1 (the larger overflow represents '255').
              keyInputText[13] = textBorder[13] + textBorder[17] + 1;
            }
            else {
              // low X coordinate - 15 (padding) + low width + 'j' for space
              keyInputText[12] = (textBorder[12] - 15 + textBorder[16] - k) + j;
              // high X coordiante + high width
              keyInputText[13] = textBorder[13] + textBorder[17];
            }

            // '-15' is an arbitrary number to make the text fit in the box.
            previousKeyInput12 = (textBorder[12] - 15 + textBorder[16] - k) + j;
            previousKeyInput13 = textBorder[13] + textBorder[17];
            // Overflow for the decreasing x coordinate.
            if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
              keyInputText[12] = previousKeyInput12 - 255;
              keyInputText[13] = previousKeyInput13 + 1;
            }
            else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
              keyInputText[12] = previousKeyInput12;
              keyInputText[13] = previousKeyInput13;
            }
            else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
              keyInputText[12] = previousKeyInput12 + 255;
              keyInputText[13] = previousKeyInput13 - 1;
            }
            else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
              keyInputText[12] = previousKeyInput12 + 510;
              keyInputText[13] = previousKeyInput13 - 2;
            }
            else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
              keyInputText[12] = previousKeyInput12 + 765;
              keyInputText[13] = previousKeyInput13 - 3;
            }
            else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
              keyInputText[12] = previousKeyInput12 + 1020;
              keyInputText[13] = previousKeyInput13 - 4;
            }
            else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
              keyInputText[12] = previousKeyInput12 + 1275;
              keyInputText[13] = previousKeyInput13 - 5;
            }
            else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
              keyInputText[12] = previousKeyInput12 + 1530;
              keyInputText[13] = previousKeyInput13 - 6;
            }
            else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
              keyInputText[12] = previousKeyInput12 + 1785;
              keyInputText[13] = previousKeyInput13 - 7;
            }
            else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
              keyInputText[12] = previousKeyInput12 + 2040;
              keyInputText[13] = previousKeyInput13 - 8;
            }
            else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
              keyInputText[12] = previousKeyInput12 + 2295;
              keyInputText[13] = previousKeyInput13 - 9;
            }
            // 'write()' if the text coordinate is greater than the left most text window boundary. 0
            // Left most text window boundary.
            if ((keyInputText[13] > textBorder[13]) || (keyInputText[13] == textBorder[13] && keyInputText[12] >= textBorder[12]) ) {
              //printf("char[%d] %c\n", i, charKeyInput[i]);
              //printf("  keyInputText[12] %d  keyInputText[13] %d\n", keyInputText[12], keyInputText[13]);
              // The text string.
//another text string
              keyInputText[18] = charKeyInput[i];
              keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
            }
            else {
              //printf("  charSkip\n");
              // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
              //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
              charSkip = 0;
              //printf("  not writtenchar[%d * %d] %c\n", i, charSkip, charKeyInput[i]);
            }
            i++;
            // Space incrementer.
            j = j + 10;
          }
          // Increments for the next character in the input window.
          //intKeyInputIterator++;
        }
        // Resize the buttons to 1.) when 'eventCode == 12' error.
        else if (screenCheckWidthOne == 1) {
          screenCheckOne = 1;
          // +20 additional buttons
          //printf("    resize buttons to 1.)\n");
          //int windowLowHeightTwo = 34; // Maximum screen height.
          //int windowHighHeightTwo = 4;
          //int windowLowHeightOne = 10; // Scientific height.
          //int windowHighHeightOne = 2;            // Number of buttons.
          numberButtons = 41;    // n - 1          - the number of buttons + 1 for the 'intButtonY' that increments every 8 buttons (the loop uses 'i < numberButtons' )
          buttonElements = 20;   //                - used in the packet 'buttonBorderOne[numberButtons][buttonElements]' and other functions:
          // size
          //intButtonX = 50;       // New row X
          intButtonXPlus = 50;   // First button X - is incremented with 'buttonXSpace' and reset each now row with 'intButtonX'
          intButtonY = 100;      // First button Y - is incremented with 'buttonYSpace' every 4 buttons with 'buttonColumns'
          //intButtonWidth = 50;   // First button width
          //intButtonHeight = 50;  // First button height
          // Space between buttons.
          //buttonXSpace = 60;
          //buttonYSpace = 60;
          buttonColumns = 8;
          // The char packets to change the arrangement of the polygon buttons when the screen is
          // resized to the '1.)' dimensions.
          // +20 additional buttons
          //unsigned char buttonBorderXXYYOne[160]; // 4 (k, k+1, k+2, etc.) measurements X 40 buttons
          //unsigned char buttonBorderOne[numberButtons][buttonElements];
          //unsigned char subsetButtonBorder[buttonElements];
          // One way is to convert with multiplication in a loop, add low and high values, and divide.
          // This way is hardcoded to avoid nested while loops.
          //
          if (geometryRead[17] == 1) {
            currentWindowWidthHigh = 255;
          }
          else if (geometryRead[17] == 2) {
            currentWindowWidthHigh = 510;
          }
          else if (geometryRead[17] == 3) {
            currentWindowWidthHigh = 765;
          }
          else if (geometryRead[17] == 4) {
            currentWindowWidthHigh = 1020;
          }
          else if (geometryRead[17] == 5) {
            currentWindowWidthHigh = 1275;
          }
          else if (geometryRead[17] == 6) {
            currentWindowWidthHigh = 1530;
          }
          else if (geometryRead[17] == 7) {
            currentWindowWidthHigh = 1785;
          }
          else if (geometryRead[17] == 8) {
            currentWindowWidthHigh = 2040;
          }
          else if (geometryRead[17] == 9) {
            currentWindowWidthHigh = 2295;
          }
          //// 172 > 174               2
          //printf("geometryRead[17]: %d == windowHighWidthOne:  %d\n", geometryRead[17], windowHighWidthOne);  // 2
          //printf("  geometryRead[16]: %d <= windowLowWidthOne:  %d\n", geometryRead[16], windowLowWidthOne);  // 250
          // Combined low and high width. Accounts for window edge to first button/last button to edge and space between inner buttons (n-1).
          currentWidthLowHigh = currentWindowWidthHigh + geometryRead[16] - (intButtonX * 2) - (10 * (buttonColumns-1) );          // geometryRead[17] + geometryRead[16]
          columnWidthLowHigh = 25;
          if (buttonColumns == 8) {
            // Rounds 'currentWidthLowHigh' down to multiples of 50. 'columnWidthLowHigh' is incremented by 'm' + 'p' or '2 + 1':
            // currentWidthLowHigh =  50 / 5 = 10    25 / 5 =  5    2 / 2 = 1
                                   // 100 / 5 = 20    50 / 5 = 10    4 / 2 = 2
                                   // 150 / 5 = 30                   6 / 2 = 3
                                   // 200 / 5 = 40
                                   // 250 / 5 = 50
            // Not a complete answer since it doesn't use division.
             // currentWidthLowHigh
            //m = 75;
            //int p = 25;
            m = 62.5;
            p = 37.5;
            //m = 70;
            //p = 30;
            while (m < 2295) {
              //printf("m + 5: %d  columnWidthLowHigh: %d\n", m+p, columnWidthLowHigh);
              if ( (currentWidthLowHigh < (p + m)) && (currentWidthLowHigh >= (0 + m)) ) {
                currentWidthLowHigh = m;
                break;
              }
              columnWidthLowHigh = columnWidthLowHigh + 5;  // '5' is the button height's incrementor.
              m = m + p;
            }
            //columnWidthLowHigh = columnWidthLowHigh - 5;
            //printf("currentWidthLowHigh: %d  columnWidthLowHigh: %d\n\n", currentWidthLowHigh, columnWidthLowHigh);
          }
          // 'columnWidthLowHigh' remains the same (50 in the example) if below the first button's starting 'intButtonX' coordinate.
          if (columnWidthLowHigh < intButtonY) {
            columnWidthLowHigh = intButtonY;
          }
          // Calculate the height.
          if (geometryRead[19] == 1) {
            currentWindowHeightHigh = 255;
          }
          else if (geometryRead[19] == 2) {
            currentWindowHeightHigh = 510;
          }
          else if (geometryRead[19] == 3) {
            currentWindowHeightHigh = 765;
          }
          else if (geometryRead[19] == 4) {
            currentWindowHeightHigh = 1020;
          }
          else if (geometryRead[19] == 5) {
            currentWindowHeightHigh = 1275;
          }
          else if (geometryRead[19] == 6) {
            currentWindowHeightHigh = 1530;
          }
          else if (geometryRead[19] == 7) {
            currentWindowHeightHigh = 1785;
          }
          else if (geometryRead[19] == 8) {
            currentWindowHeightHigh = 2040;
          }
          else if (geometryRead[19] == 9) {
            currentWindowHeightHigh = 2295;
          }
          //printf("currentWindowHeightHigh: %d\n", currentWindowHeightHigh);
          // Combined low and high width. Accounts for window edge to top button button to edge, space above/below inner buttons (n-1) and bottom edge.
                                                             //  textBorder[18] = 30; + 60 <= the buttonYSpace
          currentHeightLowHigh = currentWindowHeightHigh + geometryRead[18] - 90 - (10 * (buttonRows-1) - 50);          // geometryRead[19] + geometryRead[18]
          //printf("currentWindowHeightHigh  %d  +  geometryRead[18]  = %d  currentHeightLowHigh  %d\n", currentWindowHeightHigh, geometryRead[18], currentHeightLowHigh);
          rowHeightLowHigh = 0;
          if (buttonRows == 5) {
            // Rounds 'currentHeightLowHigh' down to multiples of 50. 'rowHeightLowHigh' is incremented by 'm' + 'p' or '2 + 1':
            // currentHeightLowHigh =  50 / 5 = 10    25 / 5 =  5    2 / 2 = 1
                                   // 100 / 5 = 20    50 / 5 = 10    4 / 2 = 2
                                   // 150 / 5 = 30                   6 / 2 = 3
                                   // 200 / 5 = 40
                                   // 250 / 5 = 50
            // Not a complete answer since it doesn't use division.
             // currentHeightLowHigh
            //m = 75;
            //int p = 25;
            m = 75;
            p = 25;
            while (m < 2295) {
              //printf("m + 5: %d  rowHeightLowHigh: %d\n", m+p, rowHeightLowHigh);
              if ( (currentHeightLowHigh < (p + m)) && (currentHeightLowHigh >= (0 + m)) ) {
                currentHeightLowHigh = m;
                break;
              }
              rowHeightLowHigh = rowHeightLowHigh + 5;  // '5' is the button height's incrementor.
              m = m + p;
            }
            //rowHeightLowHigh = rowHeightLowHigh - 5;
            //printf("currentHeightLowHigh: %d  rowHeightLowHigh: %d\n\n", currentHeightLowHigh, rowHeightLowHigh);
          }
            //columnWidthLowHigh = columnWidthLowHigh - 50;
          // 'rowHeightLowHigh' remains the same (50 in the example) if below the first button's starting 'intButtonX' coordinate.
          if (rowHeightLowHigh < intButtonX) {
            rowHeightLowHigh = intButtonX;
          }
          //intButtonXPlus = 50;   // First button X - is incremented with 'buttonXSpace' and reset each now row with 'intButtonX'
          intButtonWidth = columnWidthLowHigh - columnReduce;        // First button width
          intButtonHeight = rowHeightLowHigh;         // First button height
          buttonXSpace = columnWidthLowHigh - columnReduce + 10;     // Plus space between button columns.
          // '10' is the space between buttons and includes the height of the button for 'buttonYSpace'.
          buttonYSpace = rowHeightLowHigh + 10;       // Plus space between button rows.
          //printf("currentWidthLowHigh: %d\n", currentWidthLowHigh);
          i = 1;
          k = 0;
          // Second 'while' to resize and move buttons continuously for padding. The previous conditionals are to
          // reset the arrangement and add 20 buttons. May or maynot have to resize buttons.
          while (i < numberButtons) {
            //printf("i: %d\n", i);
            //printf("k: %d\n", k);
            // 'k' is used to increment elements for 'buttonBorderXXYYOne[0] - [160]'.
            k = (i - 1) * 4;
////////////////
            // Accounts for overflow since unsigned char range is 0-255.
            // Each int coordinate is represented with two sequential bytes in the char[].
            // The X or horizontal coordinate.
            intButtonXPlusLow = intButtonXPlus;
            if (intButtonXPlus < 256) {
              intButtonXPlusLow = intButtonXPlus;
              intButtonXPlusHigh = 0;
            }
            else if (intButtonXPlus > 255 && intButtonXPlus < 511) {
              intButtonXPlusLow = intButtonXPlus - 255;
              intButtonXPlusHigh = 1;
            }
            else if (intButtonXPlus > 510 && intButtonXPlus < 766) {
              intButtonXPlusLow = intButtonXPlus - 510;
              intButtonXPlusHigh = 2;
            }
            else if (intButtonXPlus > 765 && intButtonXPlus < 1021) {
              intButtonXPlusLow = intButtonXPlus - 765;
              intButtonXPlusHigh = 3;
            }
            else if (intButtonXPlus > 1020 && intButtonXPlus < 1276) {
              intButtonXPlusLow = intButtonXPlus - 1020;
              intButtonXPlusHigh = 4;
            }
            else if (intButtonXPlus > 1275 && intButtonXPlus < 1531) {
              intButtonXPlusLow = intButtonXPlus - 1275;
              intButtonXPlusHigh = 5;
            }
            else if (intButtonXPlus > 1530 && intButtonXPlus < 1786) {
              intButtonXPlusLow = intButtonXPlus - 1530;
              intButtonXPlusHigh = 6;
            }
            else if (intButtonXPlus > 1785 && intButtonXPlus < 2041) {
              intButtonXPlusLow = intButtonXPlus - 1785;
              intButtonXPlusHigh = 7;
            }
            else if (intButtonXPlus > 2040 && intButtonXPlus < 2296) {
              intButtonXPlusLow = intButtonXPlus - 2040;
              intButtonXPlusHigh = 8;
            }
            else if (intButtonXPlus > 2295 && intButtonXPlus < 2551) {
              intButtonXPlusLow = intButtonXPlus - 2295;
              intButtonXPlusHigh = 9;
            }
            // Opcode '67' - button polyline
            buttonBorderOne[i][12] = intButtonXPlusLow;
            buttonBorderOne[i][13] = intButtonXPlusHigh;
            // Opcode '70' - button polygon
            buttonPolyfillOne[i][12] = intButtonXPlusLow;
            buttonPolyfillOne[i][13] = intButtonXPlusHigh;
            // overflow for 'screenSizeOne'
            // Opcode 76 - button text - division is a power of two and avoids a nested loop.
            // overflow for 'screenSizeOne'.
            buttonText1213 = intButtonXPlus + (intButtonWidth / 2) - 6;
            if (buttonText1213 < 256) {
              buttonTextOne[i][12] = buttonText1213;
              buttonTextOne[i][13] = 0;
            }
            else if (buttonText1213 > 255 && buttonText1213 < 511) {
              buttonTextOne[i][12] = buttonText1213 - 255;
              buttonTextOne[i][13] = 1;
            }
            else if (buttonText1213 > 510 && buttonText1213 < 766) {
              buttonTextOne[i][12] = buttonText1213 - 510;
              buttonTextOne[i][13] = 2;
            }
            else if (buttonText1213 > 765 && buttonText1213 < 1021) {
              buttonTextOne[i][12] = buttonText1213 - 765;
              buttonTextOne[i][13] = 3;
            }
            else if (buttonText1213 > 1020 && buttonText1213 < 1276) {
              buttonTextOne[i][12] = buttonText1213 - 1020;
              buttonTextOne[i][13] = 4;
            }
            else if (buttonText1213 > 1275 && buttonText1213 < 1531) {
              buttonTextOne[i][12] = buttonText1213 - 1275;
              buttonTextOne[i][13] = 5;
            }
            else if (buttonText1213 > 1530 && buttonText1213 < 1786) {
              buttonTextOne[i][12] = buttonText1213 - 1530;
              buttonTextOne[i][13] = 6;
            }
            else if (buttonText1213 > 1785 && buttonText1213 < 2041) {
              buttonTextOne[i][12] = buttonText1213 - 1785;
              buttonTextOne[i][13] = 7;
            }
            else if (buttonText1213 > 2040 && buttonText1213 < 2296) {
              buttonTextOne[i][12] = buttonText1213 - 2040;
              buttonTextOne[i][13] = 8;
            }
            else if (buttonText1213 > 2295 && buttonText1213 < 2551) {
              buttonTextOne[i][12] = buttonText1213 - 2295;
              buttonTextOne[i][13] = 9;
            }
            // Calculates the X limit border for the '40' buttons using the first width 'intButtonWidth' or 'buttonBorder[1][16]'.
            // Mouse click input is defined in the while (1) loop and formatted
            // as a 2 byte overflow since 'read()' uses 'char[]'.
            // overflow for 'screenSizeOne'
            if ((intButtonXPlus + intButtonWidth) < 256) {
              buttonBorderXXYYOne[k] = intButtonXPlus + intButtonWidth;
              buttonBorderXXYYOne[k + 1] = 0;
            }
            else if ((intButtonXPlus + intButtonWidth) > 255 && (intButtonXPlus + intButtonWidth) < 511) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 255;
              buttonBorderXXYYOne[k + 1] = 1;
            }
            else if ((intButtonXPlus + intButtonWidth) > 510 && (intButtonXPlus + intButtonWidth) < 766) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 510;
              buttonBorderXXYYOne[k + 1] = 2;
            }
            else if ((intButtonXPlus + intButtonWidth) > 765 && (intButtonXPlus + intButtonWidth) < 1021) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 765;
              buttonBorderXXYYOne[k + 1] = 3;
            }
            else if ((intButtonXPlus + intButtonWidth) > 1020 && (intButtonXPlus + intButtonWidth) < 1276) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 1020;
              buttonBorderXXYYOne[k + 1] = 4;
            }
            else if ((intButtonXPlus + intButtonWidth) > 1275 && (intButtonXPlus + intButtonWidth) < 1531) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 1275;
              buttonBorderXXYYOne[k + 1] = 5;
            }
            else if ((intButtonXPlus + intButtonWidth) > 1530 && (intButtonXPlus + intButtonWidth) < 1786) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 1530;
              buttonBorderXXYYOne[k + 1] = 6;
            }
            else if ((intButtonXPlus + intButtonWidth) > 1785 && (intButtonXPlus + intButtonWidth) < 2041) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 1785;
              buttonBorderXXYYOne[k + 1] = 7;
            }
            else if ((intButtonXPlus + intButtonWidth) > 2040 && (intButtonXPlus + intButtonWidth) < 2296) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 2040;
              buttonBorderXXYYOne[k + 1] = 8;
            }
            else if ((intButtonXPlus + intButtonWidth) > 2295 && (intButtonXPlus + intButtonWidth) < 2551) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 2295;
              buttonBorderXXYYOne[k + 1] = 9;
            }

///////

            // Calculates the Y limit border for the '20' buttons using the dimensions plus the first height 'intButtonHeight' or 'buttonBorderOne[1][16]'.
            if ((buttonBorderOne[i][14] + intButtonHeight) > 256) {
              buttonBorderYDivision = (buttonBorderOne[i][14] + intButtonHeight) / 256;
              buttonBorderYRemainder = (buttonBorderOne[i][14] + intButtonHeight) % 256;
              buttonBorderY14 = buttonBorderYRemainder;
              buttonBorderY15 = buttonBorderOne[i][15] + buttonBorderYDivision;
            }
            else {
              buttonBorderY14 = buttonBorderOne[i][14] + intButtonHeight;
              buttonBorderY15 = buttonBorderOne[i][15];
            }
            buttonBorderXXYYOne[k + 2] = buttonBorderY14;
            buttonBorderXXYYOne[k + 3] = buttonBorderY15;

////////

            //printf("y buttonBorderXXYYOne[%d+2]: %d buttonBorderXXYYOne[%d+3]: %d\n\n", k, buttonBorderXXYYOne[k+2], k, buttonBorderXXYYOne[k+3]);
            // Assign default values from 0-19 excluding 12-15 since those were previously calculated.
            buttonBorderOne[i][0] = 67;
            buttonBorderOne[i][1] = 0;
            buttonBorderOne[i][2] = 0b00000101;       // '5' Request length ( n / 4)
            buttonBorderOne[i][3] = 0;
            buttonBorderOne[i][4] = windowID.one;
            buttonBorderOne[i][5] = windowID.two;
            buttonBorderOne[i][6] = windowID.three;
            buttonBorderOne[i][7] = windowID.four;
            buttonBorderOne[i][8] = gcID.one;
            buttonBorderOne[i][9] = gcID.two;
            buttonBorderOne[i][10] = gcID.three;
            buttonBorderOne[i][11] = gcID.four;
            //              12
            //              13
            //              14
            //              15
            buttonBorderOne[i][16] = intButtonWidth;
            buttonBorderOne[i][17] = 0;
            buttonBorderOne[i][18] = intButtonHeight;
            buttonBorderOne[i][19] = 0;
            // Opcode 70 'buttonPolyfillOne'
            buttonPolyfillOne[i][0] = 70;             // polyFillRectangle
            buttonPolyfillOne[i][1] = 0;
            buttonPolyfillOne[i][2] = 0b00000101;     // '5' Request length ( n / 4)
            buttonPolyfillOne[i][3] = 0;
            // Target Window ID
            buttonPolyfillOne[i][4] = windowID.one;
            buttonPolyfillOne[i][5] = windowID.two;
            buttonPolyfillOne[i][6] = windowID.three;
            buttonPolyfillOne[i][7] = windowID.four;
            buttonPolyfillOne[i][8] = gcID.one + gcIDFour;
            buttonPolyfillOne[i][9] = gcID.two;
            buttonPolyfillOne[i][10] = gcID.three;
            buttonPolyfillOne[i][11] = gcID.four;
            //                12
            //                13
            //                14
            //                15
            // Width
            buttonPolyfillOne[i][16] = intButtonWidth;
            buttonPolyfillOne[i][17] = 0;
            // Height
            buttonPolyfillOne[i][18] = intButtonHeight;
            buttonPolyfillOne[i][19] = 0;
            // Opcode 76 (imageText8) write text
            buttonTextOne[i][0] = 74; // 76?
            buttonTextOne[i][1] = 0;  // 1?
            buttonTextOne[i][2] = 5;
            buttonTextOne[i][3] = 0;
            buttonTextOne[i][4] = windowID.one;
            buttonTextOne[i][5] = windowID.two;
            buttonTextOne[i][6] = windowID.three;
            buttonTextOne[i][7] = windowID.four;
            buttonTextOne[i][8] = gcID.one + gcIDTwo;
            buttonTextOne[i][9] = gcID.two;
            buttonTextOne[i][10] = gcID.three;
            buttonTextOne[i][11] = gcID.four;
            //            12
            //            13
            //            14
            //            15
            buttonTextOne[i][16] = 1;                    // length of the string
            buttonTextOne[i][17] = 0;                    // horizontal shift between characters
            buttonTextOne[i][18] = charButtonTextOne[i-1];  // The text strings (STRING8).
            buttonTextOne[i][19] = 0;
            // Buttons 0 through 'numberButtons' space is incremented.
            // The last button space is from the edge of the window defined in Opcode 1.
            if (i < numberButtons) {
              intButtonXPlus = intButtonXPlus + buttonXSpace;
            }
            //printf("i: %d  buttonBorderOne[i][12] %d, buttonBorderOne[i][13] %d, buttonBorderOne[i][14] %d, buttonBorderOne[i][15] %d\n", i, buttonBorderOne[i][12], buttonBorderOne[i][13], buttonBorderOne[i][14], buttonBorderOne[i][15]);
            // Uses the remainder to start a new row based on 'buttonColumns'.
            if ((i % buttonColumns == 0) && (i != 0)) {
              //printf("\n");
              intButtonXPlus = intButtonX;
              intButtonY = intButtonY + buttonYSpace;
            }
            //printf("i: %d k: %d\n", i, k);
            //printf("i %d  intButtonXPlus %d  intButtonY %d\n", i, intButtonXPlus, intButtonY);
            i++;
          }

          // 6) 67 'borderRectangle' - rectangle outline.
          // Width of the text input window for 'textPolyfill' and 'textBorder'.
          //windowLowWidth;      74
          //windowHighWidth;      1

          // Avoids division (and heap memory with binary conversion) using the right most x coordinate (right most button x plus width)...->       subtracted by the left most x coordinate.
          textButtonLowPlus = ( ( buttonBorderOne[40][12] + (buttonBorderOne[40][13] * 255) + buttonBorderOne[40][16] + (buttonBorderOne[40][17] * 255) ) - (buttonBorderOne[1][12] + (buttonBorderOne[1][13] * 255) ) );
          // Overflow to 'textButtonHighWidth' if the new padded sum exceeds 255.
          if (textButtonLowPlus < 256) {
            textButtonLowWidth = textButtonLowPlus;
            textButtonHighWidth = 0;
          }
          else if (textButtonLowPlus > 255 && textButtonLowPlus < 511) {
            textButtonLowWidth = textButtonLowPlus - 255;
            textButtonHighWidth = 1;
          }
          else if (textButtonLowPlus > 510 && textButtonLowPlus < 766) {
            textButtonLowWidth = textButtonLowPlus - 510;
            textButtonHighWidth = 2;
          }
          else if (textButtonLowPlus > 765 && textButtonLowPlus < 1021) {
            textButtonLowWidth = textButtonLowPlus - 765;
            textButtonHighWidth = 3;
          }
          else if (textButtonLowPlus > 1020 && textButtonLowPlus < 1276) {
            textButtonLowWidth = textButtonLowPlus - 1020;
            textButtonHighWidth = 4;
          }
          else if (textButtonLowPlus > 1275 && textButtonLowPlus < 1531) {
            textButtonLowWidth = textButtonLowPlus - 1275;
            textButtonHighWidth = 5;
          }
          else if (textButtonLowPlus > 1530 && textButtonLowPlus < 1786) {
            textButtonLowWidth = textButtonLowPlus - 1530;
            textButtonHighWidth = 6;
          }
          else if (textButtonLowPlus > 1785 && textButtonLowPlus < 2041) {
            textButtonLowWidth = textButtonLowPlus - 1785;
            textButtonHighWidth = 7;
          }
          else if (textButtonLowPlus > 2040 && textButtonLowPlus < 2296) {
            textButtonLowWidth = textButtonLowPlus - 2040;
            textButtonHighWidth = 8;
          }
          else if (textButtonLowPlus > 2295 && textButtonLowPlus < 2551) {
            textButtonLowWidth = textButtonLowPlus - 2295;
            textButtonHighWidth = 9;
          }

          //buttonBorderOne[40][12] + (buttonBorderOne[40][13] * 255) + buttonBorderOne[40][16] + (buttonBorderOne[40][17] * 255)
          // Opcode 70 - input and display fill.
          textPolyfill[16] = textButtonLowWidth;
          textPolyfill[17] = textButtonHighWidth;
          textPolyfillWrite = write(sock, textPolyfill, sizeof(textPolyfill));
          textBorder[16] = textButtonLowWidth;
          textBorder[17] = textButtonHighWidth;
          //printf("12    right most  x %d\n", buttonBorderOne[40][12] + (buttonBorderOne[40][13] * 255) + buttonBorderOne[40][16] + (buttonBorderOne[40][17] * 255));
          //printf("  new border %d\n", intButtonXPlusLow + (intButtonXPlusHigh * 255) + intButtonWidth);
          //printf("      textBorder  x %d\n", textBorder[12] + (textBorder[13] * 255) + textBorder[16] + (textBorder[17] * 255));
          textBorderWrite = write(sock, textBorder, sizeof(textBorder));

///////////////

          j = 0;
          i = 1;
          while (i < numberButtons) {
            j = 0;
            while (j < sizeof(subsetButtonBorder)) {
              // Opcode 67, 70, 76.
              subsetButtonBorder[j] = buttonBorderOne[i][j];
              subsetButtonPolyfill[j] = buttonPolyfillOne[i][j];
              subsetButtonText[j] = buttonTextOne[i][j];
              //printf("subsetButtonBorder[%d][%d]:  %d\n", i, j, subsetButtonBorder[j]);
              j++;
            }
            //printf("\n");
            // Opcode 67, 70, 76.

// eventCode 12
// screenCheckOne

            buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
            borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
            buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
            i++;
          }

          // 'j' is the hovered button, 'k' is the first button 'j' - 8, and 'm' is the end button 'j' + 8 (numberColumns).
          // Worst case time complexity is 0(n) the size of the multiple text buttons.
          m = numberButtons;  // 40
          k = 1; // first button '1'
          // 'ii' iterates the buttons and starts at '1' like 'j', 'k', and the button char[].
          ii = 1;
          // Start of the character list uses button count 'm' to stop.
          i = 0;
          // End of the character list uses button count 'm' to stop.
          n = 0;
          // 'iii' is used to check if the starting button 'i' has been set.
          iii = 0;
          // 'iv' used to check if the first char has been 'write()'.
          iv = 0;
          // Length of the word.
          buttonText12XCountStartIterator = 1;
          previousCoordinateIterator = 0;
          subsetButtonPolyfill[8] = gcID.one + gcIDFour;
          // 'charMultiButtonTextOne[n]' has a space delimiter ' ' and a space ' ' for each single char button until the next multiple text button.
            // skips the last 12 buttons
          while (charMultiButtonTextOne[n] != '\0') {

// Step 2.4 'write()' the previous button's char[1-...n] with [ii-1] 'buttonTextOneStartCoordinate' after
// step 2.3 that determines the first char[ii] coordinates. Overflow for 255+10 = 265, 275... etc.
if (buttonTextOne12XStartCoordinate > 255) {
  buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate - 255;
  buttonTextOne13XStartCoordinate = buttonTextOne13XStartCoordinate + 1;
}

            // Step 2.0
            // End of the multiple character loop when 'ii' equals 'm+1' or the end of the 'char[]'.
            //printf("ii %d m %d     iv %d\n", ii, m, iv);
            if ((ii == m+2) || (n == (sizeof(charMultiButtonTextOne) - 1))) {
              n++;
              break;
            }
            // Step 2.2 (After 'Step 0' below).
            // For the starting button 'k'.
            // Starting char 'i' based on incrementing char 'n' when incrementing button 'ii' = starting button 'k'.
            if (ii == k && iii == 0) {
              // Single character buttons are 'n', multiple character buttons are 'n-1'.
              if (charMultiButtonTextOne[n] == ' ' && charMultiButtonTextOne[n-1] == ' ') {
                i = n;
              }
              // First button doesn't have any spaces before. Button words after single character are also 'n'.
              else if (ii == 1 || ii == 9 || ii == 17 || ii == 25 || ii == 32) {
                i = n;
              }
              else { // charMultiButtonTextOne[n] != ' '
                i = n+1;
              }
              // 'iii' is a check that indicates 'i' has been set.
              iii = 1;
            }
            // Step 2.4
            // 'write()' characters from 'charMultiButtonTextOne[n]' '.1,2,...n' and skip the '0' char since it's written in 'Step 2.3'.
            if (iv == 1) {
              // Current button 'ii' - 8 'k' text first letter 'n' minus the word length 'previousCoordinateIterator'.
              if (k == 1 || k == 9 || k == 17 || k == 25 || k == 32) {
                nn = (n+1) - previousCoordinateIterator;
              }
              else {
                nn = n+1 - previousCoordinateIterator;
              }
              // Character 'nn' is not a space'.
              if (charMultiButtonTextOne[nn] != ' ') {
                subsetButtonText[12] = buttonTextOne12XStartCoordinate;
                subsetButtonText[13] = buttonTextOne13XStartCoordinate;
                subsetButtonText[14] = buttonTextOne[ii-1][14];
                subsetButtonText[15] = buttonTextOne[ii-1][15];
                //printf("char[%d] n-iter %d  %c\n", i, nn, charMultiButtonTextOne[nn]);
                subsetButtonText[18] = charMultiButtonTextOne[nn];
                charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                //printf("  ii-1 %d nn %d len %d, char %c, 1stLowCoord %d hiCoord %d\n", ii-1, nn, previousCoordinateIterator, charMultiButtonTextOne[nn], subsetButtonText[12], subsetButtonText[13]);
                //printf("         inner buttons previous  1stLowCoord %d hiCoord %d\n", buttonTextOne[ii-1][12], buttonTextOne[ii-1][13]);
                // Increment the character 'buttonTextOne12XStartCoordinate'+ 10
                buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + buttonTextOne12XIncrementor;
              }
              if (charMultiButtonTextOne[nn] == ' ') {
                iv = 0;
              }

            }
            // Step 2.3
            // Length of the button word and first char 'write()'.
              // todo without the first button.
              // todo first row > 1 is -10 for each word
            if (iii == 1 && charMultiButtonTextOne[n] != ' ') {
              // Halts 'buttonText12XCountStartIterator' from iterating.
              // 'ii != m+1' prevents new button char 'write()'.
              // The 'break' at the start of the loop when 'ii == m+2' allows 'm' button text
              // to finish 'write()' when 'm+1' since the starting coordinate requires
              // word length from this conditional but would over'write()' the next button without 'ii != m+1'.
              if (charMultiButtonTextOne[n+1] == ' ' && iv == 0 && ii != m+1) {
                // Changes the button fill to the original color.
                //subsetButtonPolyfill[8] = gcID.one + gcIDFour;
                subsetButtonPolyfill[12] = buttonPolyfillOne[ii][12];
                subsetButtonPolyfill[13] = buttonPolyfillOne[ii][13];
                subsetButtonPolyfill[14] = buttonPolyfillOne[ii][14];
                subsetButtonPolyfill[15] = buttonPolyfillOne[ii][15];
                subsetButtonPolyfill[16] = buttonPolyfillOne[ii][16];
                subsetButtonPolyfill[17] = buttonPolyfillOne[ii][17];
                subsetButtonPolyfill[18] = buttonPolyfillOne[ii][18];
                subsetButtonPolyfill[19] = buttonPolyfillOne[ii][19];

                subsetButtonBorder[12] = buttonPolyfillOne[ii][12];
                subsetButtonBorder[13] = buttonPolyfillOne[ii][13];
                subsetButtonBorder[14] = buttonPolyfillOne[ii][14];
                subsetButtonBorder[15] = buttonPolyfillOne[ii][15];
                subsetButtonBorder[16] = buttonPolyfillOne[ii][16];
                subsetButtonBorder[17] = buttonPolyfillOne[ii][17];
                subsetButtonBorder[18] = buttonPolyfillOne[ii][18];
                subsetButtonBorder[19] = buttonPolyfillOne[ii][19];

                // eventCode 12
                // screenSizeOne multiple char words
                // - left 20 rectangles over polygons

                buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
                borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));

                // 'write()' the first 'charMultiButtonTextOne'.
                // Determine the button 'ii' first coordinate offset.
                // 'ii' is increased after this conditional in 'Step 0' thereforthly the 'write()' is '[ii-1]'.
                if (buttonText12XCountStartIterator == 4) {                         // 4 char   previousCoordinateIterator
                  buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[2]; // -15
                  buttonTextOne13XStartCoordinate = buttonTextOne[ii][13];
                }
                else if (buttonText12XCountStartIterator == 3) {                    // 3 char
                  buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[1]; // -10
                  buttonTextOne13XStartCoordinate = buttonTextOne[ii][13];
                }
                else if (buttonText12XCountStartIterator == 2) {                    // 2 char
                  buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[0]; // -5
                  buttonTextOne13XStartCoordinate = buttonTextOne[ii][13];
                }
                if (buttonTextOne12XStartCoordinate < 0) {
                  buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + 255;
                  buttonTextOne13XStartCoordinate = buttonTextOne[ii][13] - 1;
                }
                subsetButtonText[12] = buttonTextOne12XStartCoordinate;
                subsetButtonText[13] = buttonTextOne13XStartCoordinate;

                //printf("ii %d len %d 1stLowCoord %d hiCoord %d\n", ii, buttonText12XCountStartIterator, buttonTextOne12XStartCoordinate, buttonTextOne[ii][13]);
                subsetButtonText[14] = buttonTextOne[ii][14];
                subsetButtonText[15] = buttonTextOne[ii][15];
                // Current button 'ii' - 8 'k' text first letter 'n' minus the word length 'buttonText12XCountStartIterator'.
                if (k == 1 || k == 9 || k == 17 || k == 25 || k == 32) {
                  nn = (n+1) - buttonText12XCountStartIterator;
                }
                else {
                  nn = (n+1) - buttonText12XCountStartIterator;
                }
                //printf("char[%d] n-iter %d  %c\n", i, nn, charMultiButtonTextOne[nn]);
                subsetButtonText[18] = charMultiButtonTextOne[nn];
                charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                //printf("ii %d nn %d len %d, char %c, 1stLowCoord %d hiCoord %d\n", ii, nn, buttonText12XCountStartIterator, charMultiButtonTextOne[nn], subsetButtonText[12], subsetButtonText[13]);
                // Increment the first character 'buttonTextOne12XStartCoordinate'+ 10
                buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + buttonTextOne12XIncrementor;

                // 'iv' is used to check if the first 'charMultiButtonTextOne[n]' is 'write()'.
                iv = 1;

                // Reuse 'buttonText12XCountStartIterator' since the button count 'ii' is iterated after this conditional.
                previousCoordinateIterator = buttonText12XCountStartIterator;
                // Reset buttonText12XCountStartIterator
                buttonText12XCountStartIterator = 0;
              }
              // Word length iterator.
              buttonText12XCountStartIterator++;
            }
            //printf("button %d strt %d    strt chr[%d] %c char[%d] %c", ii, k, i, charMultiButtonTextOne[i], n, charMultiButtonTextOne[n]);
            // Step 2.1
            // Counts the multiple char buttons.
            if (charMultiButtonTextOne[n] != ' ') {
              // 'ii' is the button count.
              if (charMultiButtonTextOne[n+1] == ' ') {
                ii++;
              }
            }
            // Counts the single char buttons.
            else if (charMultiButtonTextOne[n-1] == ' ' && charMultiButtonTextOne[n] == ' ') {
              //subsetButtonPolyfill[8] = gcID.one + gcIDFour;
              subsetButtonPolyfill[12] = buttonPolyfillOne[ii][12];
              subsetButtonPolyfill[13] = buttonPolyfillOne[ii][13];
              subsetButtonPolyfill[14] = buttonPolyfillOne[ii][14];
              subsetButtonPolyfill[15] = buttonPolyfillOne[ii][15];
              subsetButtonPolyfill[16] = buttonPolyfillOne[ii][16];
              subsetButtonPolyfill[17] = buttonPolyfillOne[ii][17];
              subsetButtonPolyfill[18] = buttonPolyfillOne[ii][18];
              subsetButtonPolyfill[19] = buttonPolyfillOne[ii][19];

              subsetButtonBorder[12] = buttonPolyfillOne[ii][12];
              subsetButtonBorder[13] = buttonPolyfillOne[ii][13];
              subsetButtonBorder[14] = buttonPolyfillOne[ii][14];
              subsetButtonBorder[15] = buttonPolyfillOne[ii][15];
              subsetButtonBorder[16] = buttonPolyfillOne[ii][16];
              subsetButtonBorder[17] = buttonPolyfillOne[ii][17];
              subsetButtonBorder[18] = buttonPolyfillOne[ii][18];
              subsetButtonBorder[19] = buttonPolyfillOne[ii][19];

// eventCode 12 // screenSizeOne
    //single char words
      // most of the right rectangles over polygons eventCode 12
              buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
              borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
              // 'write()' the single characters.
              subsetButtonText[12] = buttonTextOne[ii][12];
              subsetButtonText[13] = buttonTextOne[ii][13];
              subsetButtonText[14] = buttonTextOne[ii][14];
              subsetButtonText[15] = buttonTextOne[ii][15];
              subsetButtonText[16] = buttonTextOne[ii][16];
              subsetButtonText[17] = buttonTextOne[ii][17];
              subsetButtonText[18] = buttonTextOne[ii][18];
              subsetButtonText[19] = buttonTextOne[ii][19];
              buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
              ii++;
            }
            n++;
          } // Closes the 'charMultiButtonTextOne[n]' loop.

          // 'write()' 'charKeyInput' when the screen is reset.
          // Space between characters.
          j = 10;
          // The starting offset is subtracted from the coordinates for the first character and
          // is the number of characters in the array 'charKeyInput[intKeyInputIterator]' multiplied
          // by the space between characters 'j'.
          // If the only character is '0', there is more padding.
          if (intKeyInputIterator == 0 && charKeyInput[intKeyInputIterator] == '0') {
            k = (j * (intKeyInputIterator + 1));
          }
          // Otherwise the loop tries to 'write()' the null-terminator.
          else {
            k = (j * (intKeyInputIterator));
          }

          i = 0;
          while (charKeyInput[i] != '\0') {
            //printf("no overflow: %d\n", (textBorder[12] - 5 + textBorder[16] - k) + j);
            // Overflow for the x coordinate.
            // '-15' is an arbitrary number to make the text fit in the box.
            if ( ((textBorder[12] - 15 + textBorder[16] - k) + j ) > 255) {
              // (low X coordinate - 15 (padding) + low width + 'j' for space) - 255
              keyInputText[12] = ( (textBorder[12] - 15 + textBorder[16] - k) + j) - 255;
              // (high X coordiante + high width) + 1 (the larger overflow represents '255').
              keyInputText[13] = textBorder[13] + textBorder[17] + 1;
            }
            else {
              // low X coordinate - 15 (padding) + low width + 'j' for space
              keyInputText[12] = (textBorder[12] - 15 + textBorder[16] - k) + j;
              // high X coordiante + high width
              keyInputText[13] = textBorder[13] + textBorder[17];
            }
            // '-15' is an arbitrary number to make the text fit in the box.
            previousKeyInput12 = (textBorder[12] - 15 + textBorder[16] - k) + j;
            previousKeyInput13 = textBorder[13] + textBorder[17];
            // Overflow for the decreasing x coordinate.
            if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
              keyInputText[12] = previousKeyInput12 - 255;
              keyInputText[13] = previousKeyInput13 + 1;
            }
            else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
              keyInputText[12] = previousKeyInput12;
              keyInputText[13] = previousKeyInput13;
            }
            else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
              keyInputText[12] = previousKeyInput12 + 255;
              keyInputText[13] = previousKeyInput13 - 1;
            }
            else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
              keyInputText[12] = previousKeyInput12 + 510;
              keyInputText[13] = previousKeyInput13 - 2;
            }
            else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
              keyInputText[12] = previousKeyInput12 + 765;
              keyInputText[13] = previousKeyInput13 - 3;
            }
            else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
              keyInputText[12] = previousKeyInput12 + 1020;
              keyInputText[13] = previousKeyInput13 - 4;
            }
            else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
              keyInputText[12] = previousKeyInput12 + 1275;
              keyInputText[13] = previousKeyInput13 - 5;
            }
            else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
              keyInputText[12] = previousKeyInput12 + 1530;
              keyInputText[13] = previousKeyInput13 - 6;
            }
            else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
              keyInputText[12] = previousKeyInput12 + 1785;
              keyInputText[13] = previousKeyInput13 - 7;
            }
            else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
              keyInputText[12] = previousKeyInput12 + 2040;
              keyInputText[13] = previousKeyInput13 - 8;
            }
            else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
              keyInputText[12] = previousKeyInput12 + 2295;
              keyInputText[13] = previousKeyInput13 - 9;
            }
            // 'write()' if the text coordinate is greater than the left most text window boundary. 1
            // Left most text window boundary.
            if ((keyInputText[13] > textBorder[13]) || (keyInputText[13] == textBorder[13] && keyInputText[12] >= textBorder[12]) ) {
              //printf("char[%d] %c\n", i, charKeyInput[i]);
              //printf("  keyInputText[12] %d  keyInputText[13] %d\n", keyInputText[12], keyInputText[13]);
              // The text string.
              keyInputText[18] = charKeyInput[i];
              keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
            }
            else {
              //printf("  charSkip\n");
              // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
              //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
              charSkip = 0;
              //printf("  not writtenchar[%d * %d] %c\n", i, charSkip, charKeyInput[i]);
            }
            i++;
            // Space incrementer.
            j = j + 10;
          }
          // Increments for the next character in the input window.
          //intKeyInputIterator++;
        }
        // Switch to 2.) screen
        else if (screenCheckWidthTwo == 1) {
          // Clear the window with opcode 61.
          clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
          printf("Resized buttons to 2.)\n");
        }
      }






      // Resize and redraw the buttons when the window is resized.
      //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
      //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
      else if (eventCode == 22) { // not the first 10 'eventCode' 'read()'
        windowCheck = 0;
        // XY coordinates
        //printf("responseWindowInput[%d]\n", responseWindowInput[16]);
        //printf("responseWindowInput[%d]\n", responseWindowInput[17]);
        //printf("responseWindowInput[%d]\n", responseWindowInput[18]);
        //printf("responseWindowInput[%d]\n", responseWindowInput[19]);
        // width
        printf("    eventCode == 22\n");
        //printf("responseWindowInput[20] %d\n", responseWindowInput[20]);
        //printf("responseWindowInput[21] %d\n\n", responseWindowInput[21]);
        // height
        //printf("responseWindowInput[22] %d\n", responseWindowInput[22]);
        //printf("responseWindowInput[23] %d\n", responseWindowInput[23]);

        // Redefine the 'clearArea' opcode 61 packet to the current specifications.
        clearArea[8] = responseWindowInput[16];
        clearArea[9] = responseWindowInput[17];
        clearArea[10] = responseWindowInput[18];
        clearArea[11] = responseWindowInput[19];
        clearArea[12] = responseWindowInput[20];
        clearArea[13] = responseWindowInput[21];
        clearArea[14] = responseWindowInput[22];
        clearArea[15] = responseWindowInput[23];

        screenCheckWidthZero = 0;
        screenCheckWidthOne = 0;
        screenCheckWidthTwo = 0;
        // Determines the screen size and button orientation. To reduce 8 int (8 * 4 bytes), nest the height conditionals in the width and repeat the entire
        // code block every time but that is overkill. The width splits based on 'responseWindowInput[20]' the '1-255' number when the
        // 'responseWindowInput[21]' '1-10' number is equal to 'windowHighWidthOne'.
            // int windowLowWidth = 74;   // Defined at the begining of 'drawWindow()'.
            // int windowHighWidth = 1;
            // int windowLowHeight = 184; // Height of the window.
            // int windowHighHeight = 1;

            // int windowLowHeightOne = 10;  // Scientific height.
            // int windowHighHeightOne = 2;
            // int windowLowWidthOne = 250;  // Scientific button arrangement width.
            // int windowHighWidthOne = 2;
        //printf("responseWindowInput[21]: %d == windowHighWidthOne:  %d\n", responseWindowInput[21], windowHighWidthOne);
        //printf("  responseWindowInput[20]: %d <= windowLowWidthOne:  %d\n", responseWindowInput[20], windowLowWidthOne);
        if (responseWindowInput[21] == windowHighWidthOne) {
          if (responseWindowInput[20] <= windowLowWidthOne) {
            screenCheckWidthZero = 1;
          }
          else if (responseWindowInput[20] > windowLowWidthOne) {
            screenCheckWidthOne = 1;
          }
        }
        else if (responseWindowInput[21] < windowHighWidthOne) {
          screenCheckWidthZero = 1;
        }
        else if (responseWindowInput[21] > windowHighWidthOne) {
          screenCheckWidthOne = 1;
        }
        else if (responseWindowInput[21] == windowHighWidthTwo) {
          screenCheckWidthTwo = 1;
        }
        //printf("eventCode 22  screenCheckWidthZero: %d\n", screenCheckWidthZero);
        //printf("eventCode 22  screenCheckWidthOne: %d\n", screenCheckWidthOne);
        //printf("eventCode 22  screenCheckWidthTwo: %d\n", screenCheckWidthTwo);
        // Switch to 0.) screen
        if (screenCheckWidthZero == 1) {
          screenCheckZero = 1;
          printf("screen 0\n");
          // Clear the window with opcode 61.
          clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
          //buttonBorderXXYY[80];
          // size
          intButtonY = 100;      // First button Y - is incremented with 'buttonYSpace' every 4 buttons with 'buttonColumns'\
          intButtonX = 50;       // New row X
          numberButtons = 21;    // n - 1          - the number of buttons + 1 for the 'intButtonY' that increments every 4 buttons (the loop uses 'i < numberButtons' )
          buttonElements = 20;   //                - used in the packet 'buttonBorder[numberButtons][buttonElements]' and other functions:
          buttonColumns = 4;    // Uses the right bit shifting shortcut division and has to be powers of 2.
                                // i.e.'2, 4, 8, 16...'
          buttonRows = 5;
          // The original 20 buttons for 0.) screen size.
          // One way is to convert with multiplication in a loop, add low and high values, and divide.
          // This way is hardcoded to avoid nested while loops.
          if (responseWindowInput[21] == 1) {
            currentWindowWidthHigh = 255;
          }
          else if (responseWindowInput[21] == 2) {
            currentWindowWidthHigh = 510;
          }
          else if (responseWindowInput[21] == 3) {
            currentWindowWidthHigh = 765;
          }
          else if (responseWindowInput[21] == 4) {
            currentWindowWidthHigh = 1020;
          }
          else if (responseWindowInput[21] == 5) {
            currentWindowWidthHigh = 1275;
          }
          else if (responseWindowInput[21] == 6) {
            currentWindowWidthHigh = 1530;
          }
          else if (responseWindowInput[21] == 7) {
            currentWindowWidthHigh = 1785;
          }
          else if (responseWindowInput[21] == 8) {
            currentWindowWidthHigh = 2040;
          }
          else if (responseWindowInput[21] == 9) {
            currentWindowWidthHigh = 2295;
          }
          // Combined low and high width. Accounts for window edge to first button/last button to edge and space between inner buttons (n-1).
          currentWidthLowHigh = currentWindowWidthHigh + responseWindowInput[20] - (intButtonX * 2) - (10 * (buttonColumns-1) );          // responseWindowInput[21] + responseWindowInput[20]
          //printf("currentWindowWidthHigh  %d  +  responseWindowInput[20]  %d  currentWidthLowHigh  %d\n", currentWindowWidthHigh, responseWindowInput[20], currentWidthLowHigh);
          intBinaryWidthLowHigh = decimal2intBinary(currentWidthLowHigh, maxBinaryLength);
          charBinaryWidthLowHigh = intBinary2Char(intBinaryWidthLowHigh);

          // if the 'buttonColumns' is less than the width
          if (responseWindowInput[20] > buttonColumns) {
                                        // 'buttonColumns' ^ 'buttonColumnsTwoPower <- exponents for use in the bit shifting shortcut division to ignore remainders.
                                        //                    buttonColumnsTwoPower = 1, 2, 3, 4, etc.
                                        // e.g. 2^1=2, 2^2=4, 2^3=8, ... n
            buttonColumnsTwoPower;
            if (buttonColumns == 2) {
              buttonColumnsTwoPower = 1;
            }
            else if (buttonColumns == 4) {
              buttonColumnsTwoPower = 2;
            }
            else if (buttonColumns == 8) {
              buttonColumnsTwoPower = 3;
            }
            else if (buttonColumns == 16) {
              buttonColumnsTwoPower = 4;
            }
            else if (buttonColumns == 32) {
              buttonColumnsTwoPower = 5;
            }
            else if (buttonColumns == 64) {
              buttonColumnsTwoPower = 6;
            }
            // 'm' is the length of the binary - 1
            m = intBinaryWidthLowHigh.one - 1;
            // 'digitRemove' is the number of digits to remove from the right side of the binary char[].
            digitRemove = 1;
            // 'dividedLength' is the new length of the divided number.
            dividedLength = m - buttonColumnsTwoPower;
/////////////////////////////
/////////////////////////////
// probably causes errors 'eventCode == 22' and 'screenSizeZero == 1'
// suggestion was to use a maximum size and '\0'.
// or assume the compiler is C99 and free memory in the loop.
            unsigned char charBinaryButtonColumnsWidthLowHigh[dividedLength];
/////////////////////////////
/////////////////////////////
            while (0 <= m) {
              //printf("digitRemove: %d   m: %d    buttonColumnsTwoPower: %d\n", digitRemove, m, buttonColumnsTwoPower);
              // Increment 'digitRemove' until it reaches the number of digits to remove.
              if (digitRemove < buttonColumnsTwoPower) {
                digitRemove++;
              }
              else if (m <= dividedLength) {
                // Set the remaining digits without the removed right bits.
                charBinaryButtonColumnsWidthLowHigh[m] = charBinaryWidthLowHigh[m];
                //printf("charBinaryWidthLow[%d]:  %c  charBinaryButtonColumnsWidthLow[%d]:  %c\n", m, charBinaryWidthLow[m], m, charBinaryButtonColumnsWidthLow[m]);
              }
              m--;
            }
              //printf("responseWindowInput[20] %d  /  buttonColumns: %d  =  %d\n", responseWindowInput[20], buttonColumns, (responseWindowInput[20] / buttonColumns));
            //printf("charBinaryWidthLow: %s  charBinaryButtonColumnsWidthLow: %s\n", charBinaryWidthLow, charBinaryButtonColumnsWidthLow);
            //printf("\n");
            // Existing function uses 'C' built-in multiplication loop in an 'exponents()' function from "arithmaticSteps.c".
              // 20260921 Previous 'binary2Decimal' function used 'free()' at the end.
            intBinaryButtonColumnsWidthLowHigh = binary2Decimal(charBinaryButtonColumnsWidthLowHigh, (dividedLength + 1));
              //printf("intBinaryButtonColumnsWidthLowHigh: %d  =  charBinaryButtonColumnsWidthLowHigh: %s\n", intBinaryButtonColumnsWidthLowHigh, charBinaryButtonColumnsWidthLowHigh);
            // Calculate the height.
            if (responseWindowInput[23] == 1) {
              currentWindowHeightHigh = 255;
            }
            else if (responseWindowInput[23] == 2) {
              currentWindowHeightHigh = 510;
            }
            else if (responseWindowInput[23] == 3) {
              currentWindowHeightHigh = 765;
            }
            else if (responseWindowInput[23] == 4) {
              currentWindowHeightHigh = 1020;
            }
            else if (responseWindowInput[23] == 5) {
              currentWindowHeightHigh = 1275;
            }
            else if (responseWindowInput[23] == 6) {
              currentWindowHeightHigh = 1530;
            }
            else if (responseWindowInput[23] == 7) {
              currentWindowHeightHigh = 1785;
            }
            else if (responseWindowInput[23] == 8) {
              currentWindowHeightHigh = 2040;
            }
            else if (responseWindowInput[23] == 9) {
              currentWindowHeightHigh = 2295;
            }
            //printf("currentWindowHeightHigh: %d\n", currentWindowHeightHigh);
            // Combined low and high width. Accounts for window edge to top button button to edge, space above/below inner buttons (n-1) and bottom edge.
                                                               //  textBorder[18] = 30; + 60 <= the buttonYSpace
            currentHeightLowHigh = currentWindowHeightHigh + responseWindowInput[22] - 90 - (10 * (buttonRows-1) - 50);          // responseWindowInput[23] + responseWindowInput[22]
            //printf("currentWindowHeightHigh  %d  +  responseWindowInput[22]  = %d  currentHeightLowHigh  %d\n", currentWindowHeightHigh, responseWindowInput[22], currentHeightLowHigh);
            rowHeightLowHigh = 0;
            if (buttonRows == 5) {
              // Rounds 'currentHeightLowHigh' down to multiples of 50. 'rowHeightLowHigh' is incremented by 'm' + 'p' or '2 + 1':
              // currentHeightLowHigh =  50 / 5 = 10    25 / 5 =  5    2 / 2 = 1
                                     // 100 / 5 = 20    50 / 5 = 10    4 / 2 = 2
                                     // 150 / 5 = 30                   6 / 2 = 3
                                     // 200 / 5 = 40
                                     // 250 / 5 = 50
              // Not a complete answer since it doesn't use division.
               // currentHeightLowHigh
              //m = 75;
              //int p = 25;
              m = 75;
              p = 25;
              while (m < 2295) {
                //printf("m + 5: %d  rowHeightLowHigh: %d\n", m+p, rowHeightLowHigh);
                if ( (currentHeightLowHigh < (p + m)) && (currentHeightLowHigh >= (0 + m)) ) {
                  currentHeightLowHigh = m;
                  break;
                }
                rowHeightLowHigh = rowHeightLowHigh + 5;  // '5' is the button height's incrementor.
                m = m + p;
              }
              //rowHeightLowHigh = rowHeightLowHigh - 5;
              //printf("currentHeightLowHigh: %d  rowHeightLowHigh: %d\n\n", currentHeightLowHigh, rowHeightLowHigh);
            }
            // 'rowHeightLowHigh' remains the same (50 in the example) if below the first button's starting 'intButtonX' coordinate.
            if (rowHeightLowHigh < intButtonX) {
              rowHeightLowHigh = intButtonX;
            }
            //intButtonXPlus = 50;   // First button X - is incremented with 'buttonXSpace' and reset each now row with 'intButtonX'
            intButtonWidth = intBinaryButtonColumnsWidthLowHigh;   // First button width
            intButtonHeight = rowHeightLowHigh; //intBinaryButtonRowsHeightLowHigh;  // First button height
            buttonXSpace = intBinaryButtonColumnsWidthLowHigh + 10;     // Space between buttons.
            // '10' is the space between buttons and includes the height of the button for 'buttonYSpace'.
            buttonYSpace = rowHeightLowHigh + 10; //intBinaryButtonRowsHeightLowHigh + 10;
          }
          i = 1;
          k = 0;
          // 4 * 20 elements since its 2 bytes for 'X' and 2 for 'Y'.
          while (i < numberButtons) {
            // 'k' is used to increment elements for 'buttonBorderXXYY[0] - [79]'.
            k = (i - 1) * 4;
            // Accounts for overflow since unsigned char range is 0-255.
            // Each int coordinate is represented with two sequential bytes in the char[].
            // The X or horizontal coordinate.
            // If the incrementing 'intButtonXPlus' exceeds 256, it overflows to the next element.
            //printf("intButtonXPlus %d\n", intButtonXPlus);
// minor todo: apply this
// method to the height.
            intButtonXPlusLow = intButtonXPlus;
            if (intButtonXPlus < 256) {
              intButtonXPlusLow = intButtonXPlus;
              intButtonXPlusHigh = 0;
            }
            else if (intButtonXPlus > 255 && intButtonXPlus < 511) {
              intButtonXPlusLow = intButtonXPlus - 255;
              intButtonXPlusHigh = 1;
            }
            else if (intButtonXPlus > 510 && intButtonXPlus < 766) {
              intButtonXPlusLow = intButtonXPlus - 510;
              intButtonXPlusHigh = 2;
            }
            // Opcode '67' - button polyline
            buttonBorder[i][12] = intButtonXPlusLow;
            buttonBorder[i][13] = intButtonXPlusHigh;
            // Opcode '70' - button polygon
            buttonPolyfill[i][12] = intButtonXPlusLow;
            buttonPolyfill[i][13] = intButtonXPlusHigh;
            // Opcode 76 - button text - division is a power of two and avoids a nested loop.
            // overflow for 'screenSizeOne'.
            buttonText1213 = intButtonXPlus + (intButtonWidth / 2) - 6;
            if (buttonText1213 < 256) {
              buttonText[i][12] = buttonText1213;
              buttonText[i][13] = 0;
            }
            else if (buttonText1213 > 255 && buttonText1213 < 511) {
              buttonText[i][12] = buttonText1213 - 255;
              buttonText[i][13] = 1;
            }
            else if (buttonText1213 > 510 && buttonText1213 < 766) {
              buttonText[i][12] = buttonText1213 - 510;
              buttonText[i][13] = 2;
            }

            // Calculates the X limit border for the '20' buttons using the first width 'intButtonWidth' or 'buttonBorder[1][16]'.
            // Mouse click input is defined in the while (1) loop and formatted
            // as a 2 byte overflow since 'read()' uses 'char[]'.
            if ((intButtonXPlus + intButtonWidth) < 256) {
              buttonBorderXXYY[k] = intButtonXPlus + intButtonWidth;
              buttonBorderXXYY[k + 1] = 0;
            }
            else if ((intButtonXPlus + intButtonWidth) > 255 && (intButtonXPlus + intButtonWidth) < 511) {
              buttonBorderXXYY[k] = (intButtonXPlus + intButtonWidth) - 255;
              buttonBorderXXYY[k + 1] = 1;
            }
            else if ((intButtonXPlus + intButtonWidth) > 510 && (intButtonXPlus + intButtonWidth) < 766) {
              buttonBorderXXYY[k] = (intButtonXPlus + intButtonWidth) - 510;
              buttonBorderXXYY[k + 1] = 2;
            }
            // The Y or vertical coordinate is calculated identical to the X.
            if (intButtonY < 256) {
              // Opcode '67' - button polyline
              buttonBorder[i][14] = intButtonY;
              buttonBorder[i][15] = 0;
              // Opcode '70' - button polygon
              buttonPolyfill[i][14] = intButtonY;
              buttonPolyfill[i][15] = 0;
              // Opcode 76 - button text. Overflow since it's adding half the length of the 'intButtonHeight'.
              buttonText1415 = intButtonY + (intButtonHeight / 2) + 6;
              if (buttonText1415 > 255) {
                buttonText[i][14] = buttonText1415 - 255;
                buttonText[i][15] = 1;
              }
              else {
                buttonText[i][14] = buttonText1415;
                buttonText[i][15] = 0;
              }
            }
            else {
              // Opcode '67' - button polyline
              intButtonYRemainder = intButtonY % 256;
              intButtonYDivision = intButtonY / 256;
              buttonBorder[i][14] = intButtonYRemainder;
              buttonBorder[i][15] = intButtonYDivision;
              // Opcode '70' - button polygon
              buttonPolyfill[i][14] = intButtonYRemainder;
              buttonPolyfill[i][15] = intButtonYDivision;
              // Opcode 76 - button text. Overflow since it's adding half the length of the 'intButtonHeight'.
              buttonText1415 = intButtonYRemainder + (intButtonHeight / 2) + 6;
              if (buttonText1415 > 255) {
                buttonText[i][14] = buttonText1415 - 255;
                buttonText[i][15] = intButtonYDivision + 1;
              }
              else {
                buttonText[i][14] = buttonText1415;
                buttonText[i][15] = intButtonYDivision;
              }
            }
            //printf("high\nx buttonBorderXXYY[%d]: %d buttonBorderXXYY[%d+1]: %d\n", k, buttonBorderXXYY[k], k, buttonBorderXXYY[k+1]);
            // Calculates the Y limit border for the '20' buttons using the dimensions plus the first height 'intButtonHeight' or 'buttonBorder[1][16]'.
            if ((buttonBorder[i][14] + intButtonHeight) > 255) {
              buttonBorderYDivision = (buttonBorder[i][14] + intButtonHeight) / 255;
              buttonBorderYRemainder = (buttonBorder[i][14] + intButtonHeight) % 255;
              buttonBorderY14 = buttonBorderYRemainder;
              buttonBorderY15 = buttonBorder[i][15] + buttonBorderYDivision;
            }
            else {
              buttonBorderY14 = buttonBorder[i][14] + intButtonHeight;
              buttonBorderY15 = buttonBorder[i][15];
            }
            buttonBorderXXYY[k + 2] = buttonBorderY14;
            buttonBorderXXYY[k + 3] = buttonBorderY15;
            //printf("y buttonBorderXXYY[%d+2]: %d buttonBorderXXYY[%d+3]: %d\n\n", k, buttonBorderXXYY[k+2], k, buttonBorderXXYY[k+3]);
            // Assign default values from 0-19 excluding 12-15 since those were previously calculated.
            buttonBorder[i][0] = 67;
            buttonBorder[i][1] = 0;
            buttonBorder[i][2] = 0b00000101;       // '5' Request length ( n / 4)
            buttonBorder[i][3] = 0;
            buttonBorder[i][4] = windowID.one;
            buttonBorder[i][5] = windowID.two;
            buttonBorder[i][6] = windowID.three;
            buttonBorder[i][7] = windowID.four;
            buttonBorder[i][8] = gcID.one;
            buttonBorder[i][9] = gcID.two;
            buttonBorder[i][10] = gcID.three;
            buttonBorder[i][11] = gcID.four;
            //              12
            //              13
            //              14
            //              15
            buttonBorder[i][16] = intButtonWidth;
            buttonBorder[i][17] = 0;
            buttonBorder[i][18] = intButtonHeight;
            buttonBorder[i][19] = 0;
            // Opcode 70 'buttonPolyfill'
            buttonPolyfill[i][0] = 70;             // polyFillRectangle
            buttonPolyfill[i][1] = 0;
            buttonPolyfill[i][2] = 0b00000101;     // '5' Request length ( n / 4)
            buttonPolyfill[i][3] = 0;
            // Target Window ID
            buttonPolyfill[i][4] = windowID.one;
            buttonPolyfill[i][5] = windowID.two;
            buttonPolyfill[i][6] = windowID.three;
            buttonPolyfill[i][7] = windowID.four;
            buttonPolyfill[i][8] = gcID.one + gcIDFour;
            buttonPolyfill[i][9] = gcID.two;
            buttonPolyfill[i][10] = gcID.three;
            buttonPolyfill[i][11] = gcID.four;
            //                12
            //                13
            //                14
            //                15
            // Width
            buttonPolyfill[i][16] = intButtonWidth;
            buttonPolyfill[i][17] = 0;
            // Height
            buttonPolyfill[i][18] = intButtonHeight;
            buttonPolyfill[i][19] = 0;
            // sci button max width = 760
            //            125 = 100(*4)          ( 100 + 10) ;
            // intButtonXPlus = intButtonXPlus + buttonXSpace;

            // Buttons 0 through 'buttonElement' space is incremented.
            // The last button space is from the edge of the window defined in Opcode 1.
            if (i < buttonElements) {
              intButtonXPlus = intButtonXPlus + buttonXSpace;
            }
            // Uses the remainder to start a new row based on 'buttonColumns'.
            if ((i % buttonColumns == 0) && (i != 0)) {
              //printf("\n\n");
              intButtonXPlus = intButtonX;
              intButtonY = intButtonY + buttonYSpace;
            }
            //printf("i: %d k: %d\n", i, k);
            //printf("i %d  intButtonXPlus %d  intButtonY %d\n", i, intButtonXPlus, intButtonY);
            i++;
          }
          // 6) 70 polygon fill.
          textPolyfill[12] = intButtonX;
          textPolyfill[13] = 0;
          textPolyfill[14] = 10; //50;
          textPolyfill[15] = 0;
          // 6) 67 'borderRectangle' - rectangle outline.
          // Input and display box.
          textBorder[12] = intButtonX;      // x
          textBorder[13] = 0;
          // y - The 20 buttons row uses 'intButtonY' = 100
          textBorder[14] = 10; //50;
          textBorder[15] = 0;

          //windowLowWidth;      74
          //windowHighWidth;      1
          //intButtonColumnWidth = intButtonWidth * buttonColumns;

// printf("  textBorder\n");

          // textButtonLowWidth = (buttonXSpace * buttonColumns) - 10; // previously 'textButtonLowWidth * 30'
          // Width of the text input window for 'textPolyfill' and 'textBorder'.
          // 'intBinaryButtonColumnsWidthLowHigh' width of the button times 'buttonColumns' (4) number of button columns ...
          //   + width of one button space '10' times 'buttonColumns' ( - 1).
          textButtonLowPlus = (intBinaryButtonColumnsWidthLowHigh * buttonColumns) + (10 * (buttonColumns - 1));
          // Overflow to 'textButtonHighWidth' if the new padded sum exceeds 255.
          if (textButtonLowPlus < 256) {
            textButtonLowWidth = textButtonLowPlus;
            textButtonHighWidth = 0;
          }
          else if (textButtonLowPlus > 255 && textButtonLowPlus < 511) {
            textButtonLowWidth = textButtonLowPlus - 255;
            textButtonHighWidth = 1;
          }
          else if (textButtonLowPlus > 510 && textButtonLowPlus < 766) {
            textButtonLowWidth = textButtonLowPlus - 510;
            textButtonHighWidth = 2;
          }
          // ... todo overflow for screenSizeOne

          // Input and display fill.
          textPolyfill[16] = textButtonLowWidth;
          textPolyfill[17] = textButtonHighWidth;
          textPolyfillWrite = write(sock, textPolyfill, sizeof(textPolyfill));
          textBorder[16] = textButtonLowWidth;
          textBorder[17] = textButtonHighWidth;

 //printf("  right most  x %d\n", buttonBorder[20][12] + (buttonBorder[20][13] * 255) + buttonBorder[20][16] + (buttonBorder[20][17] * 255));
//printf("  new border %d\n", intButtonXPlusLow + (intButtonXPlusHigh * 255) + intButtonWidth);
 //printf("    textBorder  x %d\n", textBorder[12] + (textBorder[13] * 255) + textBorder[16] + (textBorder[17] * 255));

          // Button low height. The padding to the first row of 20 input buttons.
          //textBorder[18] = 30;
          //textBorder[19] = 0;
          textBorderWrite = write(sock, textBorder, sizeof(textBorder));
          // Button borders and button text with one character 'write()'.
          j = 0;
          i = 1;
          while (i < numberButtons) {
            j = 0;
            while (j < sizeof(subsetButtonBorder)) {
              subsetButtonBorder[j] = buttonBorder[i][j];
              subsetButtonPolyfill[j] = buttonPolyfill[i][j];
              subsetButtonText[j] = buttonText[i][j];
              //printf("subsetButtonText[j] %d      12\n", subsetButtonText[j]);
              //printf("subsetButtonBorder[%d][%d]: %d\n", i, j, subsetButtonBorder[j]);
              j++;
            }
            //printf("\n");
// eventCode == 22
// screenSizeZero
            buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
            borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
            buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
            i++;
          }




/////////////////////////////
/////////////////////////////
          // Multiple characters for buttons 1 and 2 are written through resizing the x coordinate.
          buttonText12XStartCoordinate = 0;
          // The space between characters.
          buttonText12XIncrementor = 10; // 5
          // 'i' is the button 'buttonText[j][i]' and increments in the first iteration.
          i = 1;
          // Increments characters in 'charMultiButtonText'.
          j = 0;
          charMultiButtonTextCheck = 0;
          while (i < 3) {
            // The first character's x coordinate based on the middle of the button 'buttonText[i][12]'.
            //                                    middle     +         i.e. -5
            //printf("  buttonText12XCountStart[i-1]  %d\n", buttonText12XCountStart[i-1]);
            buttonText12XStartCoordinate = buttonText[i][12] + buttonText12XCountStart[i-1];
            buttonText13XStartCoordinate = buttonText[i][13];
            if (buttonText12XStartCoordinate < 0) {
              buttonText12XStartCoordinate = buttonText[i][12] + buttonText12XCountStart[i-1] + 255;
              buttonText13XStartCoordinate = buttonText[i][13] - 1;
            }
            //printf("buttonText12XStartCoordinate: %d\n", buttonText12XStartCoordinate);
            while (j < sizeof(charMultiButtonText)) {
              // Button characters > 1 from 'charMultiButtonText[j]' use the ' ' (ascii 32) space character as a
              // seperator and the next button's first character is reset 'buttonText12XStartCoordinate'.
              if (charMultiButtonText[j] == ' ') {
                // Skips the ' ' space word delimiter.
                j++;
                break;
              }
              //printf("  [%d] startCoord %d  %d\n", j, buttonText12XStartCoordinate, buttonText13XStartCoordinate);
              // X coordinate
              if (buttonText12XStartCoordinate < 256) {
                subsetButtonText[12] = buttonText12XStartCoordinate;
                subsetButtonText[13] = buttonText13XStartCoordinate;
              }
              else if (buttonText12XStartCoordinate > 255 && buttonText12XStartCoordinate < 511) {
                subsetButtonText[12] = buttonText12XStartCoordinate - 255;
                subsetButtonText[13] = buttonText13XStartCoordinate + 1;
              }
              //printf("  %c[%d] %d %d\n", charMultiButtonText[j], j, subsetButtonText[12], subsetButtonText[13]);
              // Y coordinate
              subsetButtonText[14] = buttonText[i][14];
              subsetButtonText[15] = buttonText[i][15];
              // Incrementing character in 'charMultiButtonText' and 'write()' to the window.
              subsetButtonText[18] = charMultiButtonText[j];
              charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
              // Incrementing the low X coordinate with 'buttonText12XIncrementor'.
              //                                     previous  middle     +     5
              buttonText12XStartCoordinate = buttonText12XStartCoordinate + buttonText12XIncrementor; // 5
              j++;
            }
            //printf("  new button\n");
            i++;
          }

/////////////////////////////
/////////////////////////////

          // 'write()' 'charKeyInput' when the screen is reset.
          // Space between characters.
          j = 10;
          // The starting offset is subtracted from the coordinates for the first character and
          // is the number of characters in the array 'charKeyInput[intKeyInputIterator]' multiplied
          // by the space between characters 'j'.
          // If the only character is '0', there is more padding.
          if (intKeyInputIterator == 0 && charKeyInput[intKeyInputIterator] == '0') {
            k = (j * (intKeyInputIterator + 1));
          }
          // Otherwise the loop tries to 'write()' the null-terminator.
          else {
            k = (j * (intKeyInputIterator));
          }
          i = 0;
          while (charKeyInput[i] != '\0') {
            //printf("no overflow: %d\n", (textBorder[12] - 5 + textBorder[16] - k) + j);
            // Overflow for the x coordinate.
            // '-15' is an arbitrary number to make the text fit in the box.
            if ( ((textBorder[12] - 15 + textBorder[16] - k) + j ) > 255) {
              // (low X coordinate - 15 (padding) + low width + 'j' for space) - 255
              keyInputText[12] = ( (textBorder[12] - 15 + textBorder[16] - k) + j) - 255;
              // (high X coordiante + high width) + 1 (the larger overflow represents '255').
              keyInputText[13] = textBorder[13] + textBorder[17] + 1;
            }
            else {
              // low X coordinate - 15 (padding) + low width + 'j' for space
              keyInputText[12] = (textBorder[12] - 15 + textBorder[16] - k) + j;
              // high X coordiante + high width
              keyInputText[13] = textBorder[13] + textBorder[17];
            }
            // '-15' is an arbitrary number to make the text fit in the box.
            previousKeyInput12 = (textBorder[12] - 15 + textBorder[16] - k) + j;
            previousKeyInput13 = textBorder[13] + textBorder[17];
            // Overflow for the decreasing x coordinate.
            if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
              keyInputText[12] = previousKeyInput12 - 255;
              keyInputText[13] = previousKeyInput13 + 1;
            }
            else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
              keyInputText[12] = previousKeyInput12;
              keyInputText[13] = previousKeyInput13;
            }
            else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
              keyInputText[12] = previousKeyInput12 + 255;
              keyInputText[13] = previousKeyInput13 - 1;
            }
            else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
              keyInputText[12] = previousKeyInput12 + 510;
              keyInputText[13] = previousKeyInput13 - 2;
            }
            else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
              keyInputText[12] = previousKeyInput12 + 765;
              keyInputText[13] = previousKeyInput13 - 3;
            }
            else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
              keyInputText[12] = previousKeyInput12 + 1020;
              keyInputText[13] = previousKeyInput13 - 4;
            }
            else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
              keyInputText[12] = previousKeyInput12 + 1275;
              keyInputText[13] = previousKeyInput13 - 5;
            }
            else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
              keyInputText[12] = previousKeyInput12 + 1530;
              keyInputText[13] = previousKeyInput13 - 6;
            }
            else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
              keyInputText[12] = previousKeyInput12 + 1785;
              keyInputText[13] = previousKeyInput13 - 7;
            }
            else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
              keyInputText[12] = previousKeyInput12 + 2040;
              keyInputText[13] = previousKeyInput13 - 8;
            }
            else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
              keyInputText[12] = previousKeyInput12 + 2295;
              keyInputText[13] = previousKeyInput13 - 9;
            }
            // 'write()' if the text coordinate is greater than the left most text window boundary. 2
            // Left most text window boundary.
            if ((keyInputText[13] > textBorder[13]) || (keyInputText[13] == textBorder[13] && keyInputText[12] >= textBorder[12]) ) {
              //printf("char[%d] %c\n", i, charKeyInput[i]);
              //printf("  keyInputText[12] %d  keyInputText[13] %d\n", keyInputText[12], keyInputText[13]);
              // The text string.
              keyInputText[18] = charKeyInput[i];
              keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
            }
            else {
              //printf("  charSkip\n");
              // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
              //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
              charSkip = 0;
              //printf("  not writtenchar[%d * %d] %c\n", i, charSkip, charKeyInput[i]);
            }
            i++;
            // Space incrementer.
            j = j + 10;
          }
          // Increments for the next character in the input window.
          //intKeyInputIterator++;











///////////////////////////


//bookmark1 - eventCode 22
          if (historyCheck == 1) {
            // Redefine the 'clearArea' opcode 61 packet to the current specifications.
            // XY coordinates.
            clearArea[8] = historyButton[12];
            clearArea[9] = historyButton[13];
            clearArea[10] = historyButton[14];
            clearArea[11] = historyButton[15];
            // Width and height.
            clearArea[12] = historyButton[16];
            clearArea[13] = historyButton[17];
            clearArea[14] = historyButton[18];
            clearArea[15] = historyButton[19];
            clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
            //printf("write the history button\n");

            historyButtonPolyfill[8] = gcID.one + gcIDFour;
            historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
            borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));

            // Calculates the coordinates for one 45 degree arc and mirrors for the other 7.
            i = 0;      // x
            m = 10;     // radius
            j = m;      // y = R (radius)
            k = 1 - j;  // P = 1 - R
            // The loop draws points 0-j at the same time for each 1/8 of the circle.
            // Offset centers the circle.
            xOffset = 12;
            yOffset = 12;

            while (i <= j) {
              // Visually starts drawing at the bottom of the circle since
              // screen coordinates 'y' are drawn upside down but it's the
              // top of the circle mathematically.
              if (k < 0) {
                k = k + ((2 * i) + 1);
              }
              else if (k >= 0) {
                j--;
                k = k + ((2 * (i - j)) + 1);
              }
              //printf("x %d  y %d  p %d\n", i, j, k);
              //printf("i %d\n", i);
              // They are numbered clockwise.
              // 1) (x, -y)
              polyPoint[12] = (historyButton[12] + xOffset) + i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = historyButton[14] + yOffset - j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // These two arcs are not skipped
              // 2) (y, -x)
              polyPoint[12] = (historyButton[12] + xOffset) + j;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) - i;
              polyPoint[15] = historyButton[15];
              //polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 3) (y, x)
              polyPoint[12] = (historyButton[12] + xOffset) + j;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) + i;
              polyPoint[15] = historyButton[15];
              //polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));

              // 'write()' the arrow using the last coordinate of the third 1/8.
              if (i == j) {
                // First point.
                polyLine[12] = polyPoint[12] - 2;
                polyLine[13] = polyPoint[13];
                polyLine[14] = polyPoint[14] - 2;
                polyLine[15] = polyPoint[15];
                // Second point.
                polyLine[16] = polyPoint[12] + 1;
                polyLine[17] = polyPoint[13];
                polyLine[18] = polyPoint[14] - 5;
                polyLine[19] = polyPoint[15];
                // Third point.
                polyLine[20] = polyPoint[12] + 3;
                polyLine[21] = polyPoint[13];
                polyLine[22] = polyPoint[14] - 1;
                polyLine[23] = polyPoint[15];
                polyLineWrite = write(sock, polyLine, sizeof(polyLine));
              }

              // 4) (x, y)
              polyPoint[12] = (historyButton[12] + xOffset) + i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) + j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 5) (-x, y)
              polyPoint[12] = (historyButton[12] + xOffset) - i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) + j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 6) (-y, -x)
              polyPoint[12] = (historyButton[12] + xOffset) - j;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) + i;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 7) (-y, -x)
              polyPoint[12] = (historyButton[12] + xOffset) - j;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) - i;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 8) (-x, -y)
              polyPoint[12] = (historyButton[12] + xOffset) - i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) - j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              i++;
            }
            // gcIDSeven; - smaller font.
            // 'write()' the 'h'.
            historyText[12] = historyButton[12] + 7;                   // X
            historyText[13] = historyButton[13];
            historyText[14] = historyButton[14] + 18;                   // + 22.5; // Y
            historyText[15] = historyButton[15];
            historyText[16] = 1;                                   // length of the string
            historyText[17] = 0;                                   // horizontal shift between characters
            historyText[18] = 'h';                                 // The text strings (STRING8).
            historyText[19] = 0;
            buttonTextWrite = write(sock, historyText, sizeof(historyText));
          }
          else if (historyCheck == 0) {
            // Clear the previous button symbol.
            // XY coordinates.
            clearArea[8] = historyButton[12];
            clearArea[9] = historyButton[13];
            clearArea[10] = historyButton[14];
            clearArea[11] = historyButton[15];
            // Width and height.
            clearArea[12] = historyButton[16];
            clearArea[13] = historyButton[17];
            clearArea[14] = historyButton[18];
            clearArea[15] = historyButton[19];
            clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

            historyButtonPolyfill[8] = gcID.one + gcIDFour;
            historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
            borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));

            // Calculates the coordinates for one 45 degree arc and mirrors for the other 7.
            i = 0;      // x
            m = 10;     // radius
            j = m;      // y = R (radius)
            k = 1 - j;  // P = 1 - R
            // The loop draws points 0-j at the same time for each 1/8 of the circle.
            // Offset centers the circle.

            xOffset = 12;
            yOffset = 12;

            while (i <= j) {
              // Visually starts drawing at the bottom of the circle since
              // screen coordinates 'y' are drawn upside down but it's the
              // top of the circle mathematically.
              if (k < 0) {
                k = k + ((2 * i) + 1);
              }
              else if (k >= 0) {
                j--;
                k = k + ((2 * (i - j)) + 1);
              }
              //printf("x %d  y %d  p %d\n", i, j, k);
              //printf("i %d\n", i);
              // The 1/8 arcs are numbered clockwise and
              // these arcs are skipped:
              //   2) (y, -x)
              //   3) (y, x)
              //   6) (-y, -x)
              //   7) (-y, -x)

              // 'write()' the horizontal lines using the first
              // point from 1-8 and 4-5. The third point is repeated
              // to reuse 'polyLine' char[] from the history button.
              if (i == 5) {
                // 1) (x, -y)
                // First point.
                polyLine[12] = (historyButton[12] + xOffset) + i;
                polyLine[13] = historyButton[13];
                polyLine[14] = (historyButton[14] + yOffset) - j;
                polyLine[15] = historyButton[15];
                // 8) (-x, -y)
                // Second point.
                polyLine[16] = (historyButton[12] + xOffset) - i;
                polyLine[17] = historyButton[13];
                polyLine[18] = (historyButton[14] + yOffset) - j;
                polyLine[19] = historyButton[15];
                // Third point.
                polyLine[20] = polyLine[16];
                polyLine[21] = polyLine[17];
                polyLine[22] = polyLine[18];
                polyLine[23] = polyLine[19];
                polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                // 4) (x, y)
                // First point.
                polyLine[12] = (historyButton[12] + xOffset) + i;
                polyLine[13] = historyButton[13];
                polyLine[14] = (historyButton[14] + yOffset) + j;
                polyLine[15] = historyButton[15];
                // 5) (-x, y)
                // Second point.
                polyLine[16] = (historyButton[12] + xOffset) - i;
                polyLine[17] = historyButton[13];
                polyLine[18] = (historyButton[14] + yOffset) + j;
                polyLine[19] = historyButton[15];
                // Third point.
                polyLine[20] = polyLine[16];
                polyLine[21] = polyLine[17];
                polyLine[22] = polyLine[18];
                polyLine[23] = polyLine[19];
                polyLineWrite = write(sock, polyLine, sizeof(polyLine));
              }
              // 'write()' the 1/8 corners for 1,4,5,8 and
              // vertical and horizontal lines.
              if (i > 4) {
                // 1) (x, -y)
                polyPoint[12] = (historyButton[12] + xOffset) + i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) - j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 1 and 4 right vertical line coordinate 'write()'.
                if (i == j) {
                  // First point.
                  polyLine[12] = polyPoint[12];
                  polyLine[13] = polyPoint[13];
                  polyLine[14] = polyPoint[14];
                  polyLine[15] = polyPoint[15];
                }
                // 4) (x, y)
                polyPoint[12] = (historyButton[12] + xOffset) + i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) + j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 1 and 4 right vertical line coordinate 'write()' uses the last coordinate.
                if (i == j) {
                  // Second point.
                  polyLine[16] = polyPoint[12];
                  polyLine[17] = polyPoint[13];
                  polyLine[18] = polyPoint[14];
                  polyLine[19] = polyPoint[15];
                  // Third point.
                  polyLine[20] = polyPoint[12];
                  polyLine[21] = polyPoint[13];
                  polyLine[22] = polyPoint[14];
                  polyLine[23] = polyPoint[15];
                  polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                }
                // 5) (-x, y)
                polyPoint[12] = (historyButton[12] + xOffset) - i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) + j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 5 and 8 left vertical line coordinate 'write()'.
                if (i == j) {
                  // First point.
                  polyLine[12] = polyPoint[12];
                  polyLine[13] = polyPoint[13];
                  polyLine[14] = polyPoint[14];
                  polyLine[15] = polyPoint[15];
                }
                // 8) (-x, -y)
                polyPoint[12] = (historyButton[12] + xOffset) - i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) - j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 5 and 8 left vertical line coordinate 'write()'.
                if (i == j) {
                  // Second point.
                  polyLine[16] = polyPoint[12];
                  polyLine[17] = polyPoint[13];
                  polyLine[18] = polyPoint[14];
                  polyLine[19] = polyPoint[15];
                  // Third point.
                  polyLine[20] = polyPoint[12];
                  polyLine[21] = polyPoint[13];
                  polyLine[22] = polyPoint[14];
                  polyLine[23] = polyPoint[15];
                  polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                }
              }
              i++;
            }



/////////////


            // 'write()' the 'screen' and 'keyboard' for the button.
            // 'screen' first point.
            polyLine[12] = (historyButton[12] + xOffset) - 2;
            polyLine[13] = historyButton[13];
            polyLine[14] = (historyButton[14] + yOffset) - 5;
            polyLine[15] = historyButton[15];
            // 8) (-x, -y)
            // Second point.
            polyLine[16] = (historyButton[12] + xOffset) + 3;
            polyLine[17] = historyButton[13];
            polyLine[18] = (historyButton[14] + yOffset) - 5;
            polyLine[19] = historyButton[15];
            // Third point.
            polyLine[20] = polyLine[16];
            polyLine[21] = polyLine[17];
            polyLine[22] = polyLine[18];
            polyLine[23] = polyLine[19];
            polyLineWrite = write(sock, polyLine, sizeof(polyLine));
            i = 0;
            j = 0;
            while (i < 5) {
              // 'write()' the 'keyboard' for the button.
              //printf("i %d  j %d\n", i, j);
              // First point.
              polyLine[12] = (historyButton[12] + xOffset) + (i-1);
              polyLine[13] = historyButton[13];
              polyLine[14] = (historyButton[14] + yOffset) + (j-1); // -1;
              polyLine[15] = historyButton[15];
              // 8) (-x, -y)
              // Second point.
              polyLine[16] = (historyButton[12] + xOffset) + (i-1);
              polyLine[17] = historyButton[13];
              polyLine[18] = (historyButton[14] + yOffset) + j;
              polyLine[19] = historyButton[15];
              // Third point is repeated.
              polyLine[20] = polyLine[16];
              polyLine[21] = polyLine[17];
              polyLine[22] = polyLine[18];
              polyLine[23] = polyLine[19];
              polyLineWrite = write(sock, polyLine, sizeof(polyLine));
              // 'break' during after the second row 'write()'.
              if (i == 3 && j == 3) {
                break;
              }
              // Repeats the second row incrementing 'y' coordinate with 'j'.
              if (i == 3) {
                j = 3;
                i = 0;
              }
              // Increase 'i' or the 'x' coordiante.
              else {
                i++;
                i++;
                i++;
              }
            }
            if (screenCheckZero == 1) {
              // 'historyWindow' is exposed.
              // x, y
              // y coordinate overflow -  previously + 2
              if ((buttonBorder[4][18] * 3) + 21 < 256 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21;
                historyWindowBorder[19] = 0;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 255 && (buttonBorder[4][18] * 3) + 21 < 511 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 255;
                historyWindowBorder[19] = 1;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 510 && (buttonBorder[4][18] * 3) + 21 < 766 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 510;
                historyWindowBorder[19] = 2;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 765 && (buttonBorder[4][18] * 3) + 21 < 1021 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 765;
                historyWindowBorder[19] = 3;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1020 && (buttonBorder[4][18] * 3) + 21 < 1276 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1020;
                historyWindowBorder[19] = 4;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1275 && (buttonBorder[4][18] * 3) + 21 < 1531 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1275;
                historyWindowBorder[19] = 5;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1530 && (buttonBorder[4][18] * 3) + 21 < 1786 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1530;
                historyWindowBorder[19] = 6;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1785 && (buttonBorder[4][18] * 3) + 21 < 2041 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1785;
                historyWindowBorder[19] = 7;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 2040 && (buttonBorder[4][18] * 3) + 21 < 2296 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 2040;
                historyWindowBorder[19] = 8;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 2295 && (buttonBorder[4][18] * 3) + 21 < 2551 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 2295;
                historyWindowBorder[19] = 9;
              }
              // Clear the previous 'historyWindow' contents and 'write()'
              historyWindow[12] = 0;
              historyWindow[13] = 0;
              historyWindow[14] = buttonBorder[8][14];
              historyWindow[15] = buttonBorder[8][15];
              // width, height  + n to cover the borders.
              historyWindow[18] = historyWindowBorder[18];
              historyWindow[19] = historyWindowBorder[19];

              historyWindowBorder[12] = 0;
              historyWindowBorder[13] = 0;
              historyWindowBorder[14] = buttonBorder[8][14];
              historyWindowBorder[15] = buttonBorder[8][15];

              // 'historyWindow' slide in animation.
              // Clear the window while the window retracts.
              clearArea[8] = 0;
              clearArea[9] = 0;
              clearArea[10] = historyWindow[14];
              clearArea[11] = historyWindow[15];
              //
              //
              clearArea[14] = historyWindow[18];
              clearArea[15] = historyWindow[19];
    // Width of 'historyWindow'
    j = (buttonBorder[4][16] * 3) + 21 + 50;
              historyWindow[16] = historyWindowBorder[16];
              historyWindow[17] = historyWindowBorder[17];

              // y coordinate overflow
              if (j < 256 ) {
                clearArea[12] = j + 5;
                clearArea[13] = 0;
              }
              else if ( j > 255 && j < 511 ) {
                clearArea[12] = j - 255;
                clearArea[13] = 1;
              }
              else if ( j > 510 && j < 766 ) {
                clearArea[12] = j - 510;
                clearArea[13] = 2;
              }
              else if ( j > 765 && j < 1021 ) {
                clearArea[12] = j - 765;
                clearArea[13] = 3;
              }
              else if ( j > 1020 && j < 1276 ) {
                clearArea[12] = j - 1020;
                clearArea[13] = 4;
              }
              else if ( j > 1275 && j < 1531 ) {
                clearArea[12] = j - 1275;
                clearArea[13] = 5;
              }
              else if ( j > 1530 && j < 1786 ) {
                clearArea[12] = j - 1530;
                clearArea[13] = 6;
              }
              else if ( j > 1785 && j < 2041 ) {
                clearArea[12] = j - 1785;
                clearArea[13] = 7;
              }
              else if ( j > 2040 && j < 2296 ) {
                clearArea[12] = j - 2040;
                clearArea[13] = 8;
              }
              else if ( j > 2295 && j < 2551 ) {
                clearArea[12] = j - 2295;
                clearArea[13] = 9;
              }
              // y coordinate overflow
              if (j < 256 ) {
                historyWindowBorder[16] = j;
                historyWindowBorder[17] = 0;
              }
              else if ( j > 255 && j < 511 ) {
                historyWindowBorder[16] = j - 255;
                historyWindowBorder[17] = 1;
              }
              else if ( j > 510 && j < 766 ) {
                historyWindowBorder[16] = j - 510;
                historyWindowBorder[17] = 2;
              }
              else if ( j > 765 && j < 1021 ) {
                historyWindowBorder[16] = j - 765;
                historyWindowBorder[17] = 3;
              }
              else if ( j > 1020 && j < 1276 ) {
                historyWindowBorder[16] = j - 1020;
                historyWindowBorder[17] = 4;
              }
              else if ( j > 1275 && j < 1531 ) {
                historyWindowBorder[16] = j - 1275;
                historyWindowBorder[17] = 5;
              }
              else if ( j > 1530 && j < 1786 ) {
                historyWindowBorder[16] = j - 1530;
                historyWindowBorder[17] = 6;
              }
              else if ( j > 1785 && j < 2041 ) {
                historyWindowBorder[16] = j - 1785;
                historyWindowBorder[17] = 7;
              }
              else if ( j > 2040 && j < 2296 ) {
                historyWindowBorder[16] = j - 2040;
                historyWindowBorder[17] = 8;
              }
              else if ( j > 2295 && j < 2551 ) {
                historyWindowBorder[16] = j - 2295;
                historyWindowBorder[17] = 9;
              }
              //printf("    i %d   j %d    x %d\n", i, j, ((buttonBorder[4][16] * 3) + 50 + 20 + 2) );
              // Scroll wheel track.
              // y coordinate overflow
              //printf(" before value %d\n", historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10);
              if ((historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 256 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10);
                scrollBackgroundPolyfill[13] = 0;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 255 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 511 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 255;
                scrollBackgroundPolyfill[13] = 1;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 510 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 766 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 510;
                scrollBackgroundPolyfill[13] = 2;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 765 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1021 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 765;
                scrollBackgroundPolyfill[13] = 3;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1020 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1276 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1020;
                scrollBackgroundPolyfill[13] = 4;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1275 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1531 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1275;
                scrollBackgroundPolyfill[13] = 5;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1530 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1786 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1530;
                scrollBackgroundPolyfill[13] = 6;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1785 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 2041 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1785;
                scrollBackgroundPolyfill[13] = 7;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 2040 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 2296 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 2040;
                scrollBackgroundPolyfill[13] = 8;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 2295 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 2551 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 2295;
                scrollBackgroundPolyfill[13] = 9;
              }

              clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
              historyWindowWrite = write(sock, historyWindow, sizeof(historyWindow));
              //printf("  x %d %d\n", scrollBackgroundPolyfill[12], scrollBackgroundPolyfill[13]);
              scrollBackgroundPolyfill[14] = historyWindowBorder[14];
              scrollBackgroundPolyfill[15] = historyWindowBorder[15];
              scrollBackgroundPolyfill[16] = 10;
              scrollBackgroundPolyfill[17] = 0;
              scrollBackgroundPolyfill[18] = historyWindowBorder[18];
              scrollBackgroundPolyfill[19] = historyWindowBorder[19];
              scrollBackgroundPolyfillWrite = write(sock, scrollBackgroundPolyfill, sizeof(scrollBackgroundPolyfill));

              // x coordinate overflow.
              if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 256 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15);
                clearHistoryPolyfill[13] = 0;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 255 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 511 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 255;
                clearHistoryPolyfill[13] = 1;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 510 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 766 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 510;
                clearHistoryPolyfill[13] = 2;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 765 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1021 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 765;
                clearHistoryPolyfill[13] = 3;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1020 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1276 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1020;
                clearHistoryPolyfill[13] = 4;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1275 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1531 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1275;
                clearHistoryPolyfill[13] = 5;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1530 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1786 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1530;
                clearHistoryPolyfill[13] = 6;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1785 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 2041 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1785;
                clearHistoryPolyfill[13] = 7;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 2040 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 2296 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 2040;
                clearHistoryPolyfill[13] = 8;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 2295 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 2551 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 2295;
                clearHistoryPolyfill[13] = 9;
              }

              // y coordinate overflow
              if ((historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 256 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20;
                clearHistoryPolyfill[15] = 0;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 255 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 511 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 255;
                clearHistoryPolyfill[15] = 1;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 510 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 766 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 510;
                clearHistoryPolyfill[15] = 2;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 765 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1021 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 765;
                clearHistoryPolyfill[15] = 3;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1020 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1276 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1020;
                clearHistoryPolyfill[15] = 4;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1275 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1531 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1275;
                clearHistoryPolyfill[15] = 5;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1530 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1786 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1530;
                clearHistoryPolyfill[15] = 6;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1785 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 2041 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1785;
                clearHistoryPolyfill[15] = 7;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 2040 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 2296 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 2040;
                clearHistoryPolyfill[15] = 8;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 2295 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 2551 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 2295;
                clearHistoryPolyfill[15] = 9;
              }
              //
              clearHistoryPolyfill[16] = 50;
              clearHistoryPolyfill[17] = 0;
              clearHistoryPolyfill[18] = 20;
              clearHistoryPolyfill[19] = 0;
              //printf("  x %d %d  wd %d %d\n", clearHistoryPolyfill[12], clearHistoryPolyfill[13], clearHistoryPolyfill[16], clearHistoryPolyfill[17]);
              //clearHistoryPolyfill[8] = gcID.one + gcIDFour;
              clearHistoryPolyfillWrite = write(sock, clearHistoryPolyfill, sizeof(clearHistoryPolyfill));
              historyWindowBorderWrite = write(sock, historyWindowBorder, sizeof(historyWindowBorder));
    /////////////
              // 'write()' the 'Clear' text.
              // x coordinate overflow
              if (clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 256 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9;
                clearHistoryButton[1] = 0;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 255 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 511 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 255;
                clearHistoryButton[1] = 1;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 510 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 766 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 510;
                clearHistoryButton[1] = 2;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 765 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1021 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 765;
                clearHistoryButton[1] = 3;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1020 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1276 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1020;
                clearHistoryButton[1] = 4;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1275 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1531 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1275;
                clearHistoryButton[1] = 5;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1530 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1786 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1530;
                clearHistoryButton[1] = 6;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1785 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 2041 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1785;
                clearHistoryButton[1] = 7;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 2040 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 2296 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 2040;
                clearHistoryButton[1] = 8;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 2295 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 2551 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 2295;
                clearHistoryButton[1] = 9;
              }

              // y coordinate overflow
              if (clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 256 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12;
                clearHistoryButton[3] = 0;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 255 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 511 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 255;
                clearHistoryButton[3] = 1;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 510 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 766 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 510;
                clearHistoryButton[3] = 2;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 765 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1021 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 765;
                clearHistoryButton[3] = 3;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1020 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1276 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1020;
                clearHistoryButton[3] = 4;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1275 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1531 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1275;
                clearHistoryButton[3] = 5;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1530 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1786 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1530;
                clearHistoryButton[3] = 6;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1785 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 2041 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1785;
                clearHistoryButton[3] = 7;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 2040 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 2296 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 2040;
                clearHistoryButton[3] = 8;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 2295 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 2551 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 2295;
                clearHistoryButton[3] = 9;
              }
              clearIterator = 0;
              while (clearIterator < sizeof(clearHistoryText)) {
              //  printf("clearHistoryText[%d]  %c\n", clearIterator, clearHistoryText[clearIterator]);
                //printf("  eventCode 4 x %d %d\n", clearHistoryButton[0], clearHistoryButton[1]);
                //printf("  y %d %d\n", clearHistoryButton[2], clearHistoryButton[3]);
                clearHistory[12] = clearHistoryButton[0]; // X
                clearHistory[13] = clearHistoryButton[1];
                clearHistory[14] = clearHistoryButton[2]; // Y
                clearHistory[15] = clearHistoryButton[3];
                clearHistory[18] = clearHistoryText[clearIterator];  // The text strings (STRING8).
                clearHistoryWrite = write(sock, clearHistory, sizeof(clearHistory));
                clearHistory[12] += 7;
                // y coordinate overflow
                if (clearHistory[12] < 256 ) {
                  clearHistoryButton[0] = clearHistory[12];
                  clearHistoryButton[1] = clearHistory[13];
                }
                else if ( clearHistory[12] > 255 ) {
                  clearHistoryButton[0] = clearHistory[12] - 255;
                  clearHistoryButton[1] = clearHistory[13] + 1;
                }

                clearIterator++;
              }
              // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
              i = 0;
              // When the amount of expressions exceed the vertical window.
              // Increments 'i' using length from 'keyInputAnswerLength[]' via 'm'.
              // The scroll up or down functionality is repeated in 'eventCode == 4' on
              // button press '4' or '5' indicating input from the scroll wheel.
              if (totalCalculations > visibleCalculations-2 && visibleCalculations != 0) {
                // 'scrollM' tracks the number of increasing starting 'm' to increment the starting length 'i'.
                m = scrollM;
                previousNewM = m-1;
                // Calculates the increased starting 'i'.
                while (previousNewM >= 0) {
                  //printf("  i %d  len %d  m %d    %c\n", i, keyInputAnswerLength[m], m, charKeyInputAnswer[i]);
                  i = (i + keyInputAnswerLength[previousNewM]);
                  previousNewM--;
                }
              }
              else {
                i = 0;
                m = 0;
              }

              // Decrease scroll button size every 'n' 'scrollM'
              // Button height and y coordinate is based on number of calculations over the window
          // doesnt totally work unless convert to int and divide or use powers of two
          // maximum calculations: 51
              //printf("visibleCalculations %d  totalCalculations %d\n", visibleCalculations, totalCalculations);
              if (totalCalculations > visibleCalculations-2 && visibleCalculations != 0) {

              scrollButtonHeight = (historyWindow[18] / ( totalCalculations - (visibleCalculations-1)));
              // x coordinate overflow
              if (historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 256 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10;
                scrollButtonPolyfill[13] = 0;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 255 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 511 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 255;
                scrollButtonPolyfill[13] = 1;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 510 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 766 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 510;
                scrollButtonPolyfill[13] = 2;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 765 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1021 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 765;
                scrollButtonPolyfill[13] = 3;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1020 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1276 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1020;
                scrollButtonPolyfill[13] = 4;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1275 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1531 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1275;
                scrollButtonPolyfill[13] = 5;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1530 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1786 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1530;
                scrollButtonPolyfill[13] = 6;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1785 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 2041 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1785;
                scrollButtonPolyfill[13] = 7;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 2040 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 2296 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 2040;
                scrollButtonPolyfill[13] = 8;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 2295 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 2551 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 2295;
                scrollButtonPolyfill[13] = 9;
              }
              // y coordinate overflow
              if (historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 256 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM );
                scrollButtonPolyfill[15] = 0;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 255 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 511 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 255;
                scrollButtonPolyfill[15] = 1;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 510 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 766 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 510;
                scrollButtonPolyfill[15] = 2;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 765 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1021 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 765;
                scrollButtonPolyfill[15] = 3;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1020 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1276 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1020;
                scrollButtonPolyfill[15] = 4;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1275 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1531 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1275;
                scrollButtonPolyfill[15] = 5;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1530 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1786 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1530;
                scrollButtonPolyfill[15] = 6;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1785 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 2041 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1785;
                scrollButtonPolyfill[15] = 7;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 2040 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 2296 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 2040;
                scrollButtonPolyfill[15] = 8;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 2295 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 2551 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 2295;
                scrollButtonPolyfill[15] = 9;
              }
                //printf("scrollM %d  div %d %d  window %d\n", scrollM, scrollButtonPolyfill[14], scrollButtonPolyfill[15], historyWindow[18]);
                scrollButtonPolyfill[16] = 10;
                scrollButtonPolyfill[17] = 0;
                scrollButtonPolyfill[18] = scrollButtonHeight;
                scrollButtonPolyfill[19] = 0;
                scrollButtonPolyfillWrite = write(sock, scrollButtonPolyfill, sizeof(scrollButtonPolyfill));
              }

              /////
              // y coordinate overflow
              if ((historyWindow[14] + (historyWindow[15] * 255) + 20) < 256 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20);
                keyInputText[15] = 0;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 255 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 511 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 255;
                keyInputText[15] = 1;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 510 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 766 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 510;
                keyInputText[15] = 2;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 765 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1021 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 765;
                keyInputText[15] = 3;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1020 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1276 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1020;
                keyInputText[15] = 4;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1275 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1531 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1275;
                keyInputText[15] = 5;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1530 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1786 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1530;
                keyInputText[15] = 6;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1785 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 2041 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1785;
                keyInputText[15] = 7;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 2040 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 2296 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 2040;
                keyInputText[15] = 8;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 2295 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 2551 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 2295;
                keyInputText[15] = 9;
              }
              // 'm' and 'n' are responsible for tracking current length and increasing y coordinate.
              n = 1;
              // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
              //i = 0;
              // Decreasing space between characters.
              j = 10;
              // Equation is 'historyWindow' right x coordinate minus the length of the char spacing.
              k = (10 * keyInputAnswerLength[m]) + 25;
              // 'write()' the history input/output arithmatic 'charKeyInputAnswer[]' in the 'historyWindow'.
              while (i < charKeyInputAnswerLength) {
                // x coordinate plus 'historyWindow' width minus the current expression's length * 10, plus 'j' for character spacing.
                previousKeyInput12 = (historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255) - k) + j;
                //previousKeyInput12 = historyWindow[12] + j;

    // could probably delete this later
    //previousKeyInput13 = historyWindow[13] + historyWindow[17];

                if (previousKeyInput12 < 255) {
                  keyInputText[12] = previousKeyInput12;
                  keyInputText[13] = 0;
                }
                // Overflow for the decreasing x coordinate.
                else if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
                  keyInputText[12] = previousKeyInput12 - 255;
                  keyInputText[13] = 1;
                }
                else if ( previousKeyInput12 > 510 && previousKeyInput12 < 766 ) {
                  keyInputText[12] = previousKeyInput12 - 510;
                  keyInputText[13] = 2;
                }
                else if ( previousKeyInput12 > 765 && previousKeyInput12 < 1021 ) {
                  keyInputText[12] = previousKeyInput12 - 765;
                  keyInputText[13] = 3;
                }
                else if ( previousKeyInput12 > 1020 && previousKeyInput12 < 1276 ) {
                  keyInputText[12] = previousKeyInput12 - 1020;
                  keyInputText[13] = 4;
                }
                else if ( previousKeyInput12 > 1275 && previousKeyInput12 < 1531 ) {
                  keyInputText[12] = previousKeyInput12 - 1275;
                  keyInputText[13] = 5;
                }
                else if ( previousKeyInput12 > 1530 && previousKeyInput12 < 1786 ) {
                  keyInputText[12] = previousKeyInput12 - 1530;
                  keyInputText[13] = 6;
                }
                else if ( previousKeyInput12 > 1785 && previousKeyInput12 < 2041 ) {
                  keyInputText[12] = previousKeyInput12 - 1785;
                  keyInputText[13] = 7;
                }
                else if ( previousKeyInput12 > 2040 && previousKeyInput12 < 2296 ) {
                  keyInputText[12] = previousKeyInput12 - 2040;
                  keyInputText[13] = 8;
                }
                else if ( previousKeyInput12 > 2295 && previousKeyInput12 < 2551 ) {
                  keyInputText[12] = previousKeyInput12 - 2295;
                  keyInputText[13] = 9;
                }

                // 'write()' if the text coordinate is greater than the left most text window boundary.
                // Left most text window boundary.
                if ( (keyInputText[13] > historyWindow[13]) || (keyInputText[13] == historyWindow[13] && keyInputText[12] >= historyWindow[12]) ) {
                  //printf("text %d %d  x coord %d %d\n", keyInputText[14], keyInputText[15], (historyWindow[14] + historyWindow[18]) - 255, 1);
                  //printf("y lim %d %d\n", historyWindow[14] + historyWindow[18] - 255, keyInputText[15]);
                  //printf("2nd lim %d %d\n", ((historyWindow[14] + historyWindow[18]) - 20) - 255, keyInputText[15] );
    //                  if ( (keyInputText[15] < historyWindow[15]) || (keyInputText[15] == historyWindow[15] && keyInputText[14] <= ((historyWindow[14] + historyWindow[18]) - 20))) {
                  if ( (keyInputText[14] + (keyInputText[15] * 255) ) <= ( historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 ) {
                    // Vertical coordinate limit.
                    // The text string.
                    keyInputText[18] = charKeyInputAnswer[i];
                    //printf("%d %c  x %d\n", i, charKeyInputAnswer[i]);
                    keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
                  }
                }
                else {
                  //printf("  charSkip\n");
                  // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
                  //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
                //charSkip = 0;

                }
                // Increases the y coordinate when the current expression's length 'n' equals
                // that expression's length previously recorded on input with 'keyInputAnswerLength[m]'.
                // 'm' is increased and 'n' is reset as '0'. Space 'j' is also reset to '0'.
                //       m   0  1  2  3  4
                // '...l[m]' 5  7  6  ....
                //       n   5  7  6  ....
                if ( n == keyInputAnswerLength[m] ) {
                  m++;
                  // 'm' is ordered '1-n' height of the window. 'historyWindow' shifts text upward when
                  // 'scrollM' is greater than 0 and the difference 'm - scrollM' retains the vertical spacing.
                  if (scrollM > 0) {

                    if (( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 256 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) );
                      keyInputText[15] = 0;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 255 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 511 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 255;
                      keyInputText[15] = 1;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 510 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 766 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 510;
                      keyInputText[15] = 2;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 765 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1021 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 765;
                      keyInputText[15] = 3;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1020 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1276 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1020;
                      keyInputText[15] = 4;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1275 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1531 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1275;
                      keyInputText[15] = 5;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1530 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1786 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1530;
                      keyInputText[15] = 6;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1785 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 2041 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1785;
                      keyInputText[15] = 7;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 2040 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 2296 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 2040;
                      keyInputText[15] = 8;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 2295 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 2551 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 2295;
                      keyInputText[15] = 9;
                    }
                  }
                  else {
                    ////
                    if (( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 256 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) );
                      keyInputText[15] = 0;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 255 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 511 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 255;
                      keyInputText[15] = 1;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 510 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 766 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 510;
                      keyInputText[15] = 2;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 765 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1021 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 765;
                      keyInputText[15] = 3;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1020 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1276 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1020;
                      keyInputText[15] = 4;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1275 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1531 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1275;
                      keyInputText[15] = 5;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1530 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1786 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1530;
                      keyInputText[15] = 6;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1785 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 2041 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1785;
                      keyInputText[15] = 7;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 2040 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 2296 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 2040;
                      keyInputText[15] = 8;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 2295 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 2551 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 2295;
                      keyInputText[15] = 9;
                    }
                    ////
                  }
                  // char spacing '10' * the length of the next expression.
                  k = (10 * keyInputAnswerLength[m]) + 25;
                  j = 0;
                  n = 0;
                }
                // Length of the current arithmatic (starts at '1').
                n++;
                // Entire historical char[].
                i++;
                // Space incrementer.
                j = j + 10;
              }
            }
            if (screenCheckOne == 1) {
              //
            }
          }  // Closes the 'historyCheck == 0'




/////////////////////////












        }
        else if (screenCheckWidthOne == 1) {
          screenCheckOne = 1;
          // Clear the window with opcode 61.
          clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
          // the commented out space and size are if they need to be resized and spaced for this dimensions
          // +20 additional buttons
          printf("resize buttons to 1.)\n");
          // Resize the buttons to 1.) with the same values.
          //int windowLowHeightTwo = 34; // Maximum screen height.
          //int windowHighHeightTwo = 4;
          //int windowLowHeightOne = 10; // Scientific height.
          //int windowHighHeightOne = 2;            // Number of buttons.
          numberButtons = 41;    // n - 1          - the number of buttons + 1 for the 'intButtonY' that increments every 8 buttons (the loop uses 'i < numberButtons' )
          buttonElements = 20;   //                - used in the packet 'buttonBorder[numberButtons][buttonElements]' and other functions:
          intButtonX = 50;       // New row X
          intButtonXPlus = 50;   // First button X - is incremented with 'buttonXSpace' and reset each now row with 'intButtonX'
          intButtonY = 100;      // First button Y - is incremented with 'buttonYSpace' every 4 buttons with 'buttonColumns'
          //intButtonWidth = 50;   // First button width
          //intButtonHeight = 50;  // First button height
          // size
          buttonColumns = 8;    // Uses the right bit shifting shortcut division and has to be powers of 2.
                                // i.e.'2, 4, 8, 16...'
          buttonRows = 5;
          // The char packets to change the arrangement of the polygon buttons when the screen is
          // resized to the '1.)' dimensions.
          // +20 additional buttons
          // One way is to convert with multiplication in a loop, add low and high values, and divide.
          // This way is hardcoded to avoid nested while loops.
          if (responseWindowInput[21] == 1) {
            currentWindowWidthHigh = 255;
          }
          else if (responseWindowInput[21] == 2) {
            currentWindowWidthHigh = 510;
          }
          else if (responseWindowInput[21] == 3) {
            currentWindowWidthHigh = 765;
          }
          else if (responseWindowInput[21] == 4) {
            currentWindowWidthHigh = 1020;
          }
          else if (responseWindowInput[21] == 5) {
            currentWindowWidthHigh = 1275;
          }
          else if (responseWindowInput[21] == 6) {
            currentWindowWidthHigh = 1530;
          }
          else if (responseWindowInput[21] == 7) {
            currentWindowWidthHigh = 1785;
          }
          else if (responseWindowInput[21] == 8) {
            currentWindowWidthHigh = 2040;
          }
          else if (responseWindowInput[21] == 9) {
            currentWindowWidthHigh = 2295;
          }
          //// 172 > 174               2
          //printf("responseWindowInput[21]: %d == windowHighWidthOne:  %d\n", responseWindowInput[21], windowHighWidthOne);  // 2
          //printf("  responseWindowInput[20]: %d <= windowLowWidthOne:  %d\n", responseWindowInput[20], windowLowWidthOne);  // 250


          // Combined low and high width. Accounts for window edge to first button/last button to edge and space between inner buttons (n-1).
          currentWidthLowHigh = currentWindowWidthHigh + responseWindowInput[20] - (intButtonX * 2) - (10 * (buttonColumns-1) );          // responseWindowInput[21] + responseWindowInput[20]

          columnWidthLowHigh = 25;
          if (buttonColumns == 8) {
            // Rounds 'currentWidthLowHigh' down to multiples of 50. 'columnWidthLowHigh' is incremented by 'm' + 'p' or '2 + 1':
            // currentWidthLowHigh =  50 / 5 = 10    25 / 5 =  5    2 / 2 = 1
                                   // 100 / 5 = 20    50 / 5 = 10    4 / 2 = 2
                                   // 150 / 5 = 30                   6 / 2 = 3
                                   // 200 / 5 = 40
                                   // 250 / 5 = 50
            // Not a complete answer since it doesn't use division.
             // currentWidthLowHigh
            //m = 75;
            //p = 25;
            m = 62.5;
            p = 37.5;
            //m = 70;
            //p = 30;
            while (m < 2295) {
              //printf("m + 5: %d  columnWidthLowHigh: %d\n", m+p, columnWidthLowHigh);
              if ( (currentWidthLowHigh < (p + m)) && (currentWidthLowHigh >= (0 + m)) ) {
                currentWidthLowHigh = m;
                break;
              }
              columnWidthLowHigh = columnWidthLowHigh + 5;  // '5' is the button height's incrementor.
              m = m + p;
            }
            //columnWidthLowHigh = columnWidthLowHigh - 5;
            //printf("currentWidthLowHigh: %d  columnWidthLowHigh: %d\n\n", currentWidthLowHigh, columnWidthLowHigh);
          }
          // 'columnWidthLowHigh' remains the same (50 in the example) if below the first button's starting 'intButtonX' coordinate.
          if (columnWidthLowHigh < intButtonY) {
            columnWidthLowHigh = intButtonY;
          }

          // Calculate the height.
          if (responseWindowInput[23] == 1) {
            currentWindowHeightHigh = 255;
          }
          else if (responseWindowInput[23] == 2) {
            currentWindowHeightHigh = 510;
          }
          else if (responseWindowInput[23] == 3) {
            currentWindowHeightHigh = 765;
          }
          else if (responseWindowInput[23] == 4) {
            currentWindowHeightHigh = 1020;
          }
          else if (responseWindowInput[23] == 5) {
            currentWindowHeightHigh = 1275;
          }
          else if (responseWindowInput[23] == 6) {
            currentWindowHeightHigh = 1530;
          }
          else if (responseWindowInput[23] == 7) {
            currentWindowHeightHigh = 1785;
          }
          else if (responseWindowInput[23] == 8) {
            currentWindowHeightHigh = 2040;
          }
          else if (responseWindowInput[23] == 9) {
            currentWindowHeightHigh = 2295;
          }
          //printf("currentWindowHeightHigh: %d\n", currentWindowHeightHigh);
          // Combined low and high width. Accounts for window edge to top button button to edge, space above/below inner buttons (n-1) and bottom edge.
                                                             //  textBorder[18] = 30; + 60 <= the buttonYSpace
          currentHeightLowHigh = currentWindowHeightHigh + responseWindowInput[22] - 90 - (10 * (buttonRows-1) - 50);          // responseWindowInput[23] + responseWindowInput[22]
          //printf("currentWindowHeightHigh  %d  +  responseWindowInput[22]  = %d  currentHeightLowHigh  %d\n", currentWindowHeightHigh, responseWindowInput[22], currentHeightLowHigh);
          rowHeightLowHigh = 0;
          if (buttonRows == 5) {
            // Rounds 'currentHeightLowHigh' down to multiples of 50. 'rowHeightLowHigh' is incremented by 'm' + 'p' or '2 + 1':
            // currentHeightLowHigh =  50 / 5 = 10    25 / 5 =  5    2 / 2 = 1
                                   // 100 / 5 = 20    50 / 5 = 10    4 / 2 = 2
                                   // 150 / 5 = 30                   6 / 2 = 3
                                   // 200 / 5 = 40
                                   // 250 / 5 = 50
            // Not a complete answer since it doesn't use division.
             // currentHeightLowHigh
            //m = 75;
            //int p = 25;
            m = 75;
            p = 25;
            while (m < 2295) {
              //printf("m + 5: %d  rowHeightLowHigh: %d\n", m+p, rowHeightLowHigh);
              if ( (currentHeightLowHigh < (p + m)) && (currentHeightLowHigh >= (0 + m)) ) {
                currentHeightLowHigh = m;
                break;
              }
              rowHeightLowHigh = rowHeightLowHigh + 5;  // '5' is the button height's incrementor.
              m = m + p;
            }
            //rowHeightLowHigh = rowHeightLowHigh - 5;
            //printf("currentHeightLowHigh: %d  rowHeightLowHigh: %d\n\n", currentHeightLowHigh, rowHeightLowHigh);
          }
          // 'rowHeightLowHigh' remains the same (50 in the example) if below the first button's starting 'intButtonX' coordinate.
          if (rowHeightLowHigh < intButtonX) {
            rowHeightLowHigh = intButtonX;
          }
          //intButtonXPlus = 50;   // First button X - is incremented with 'buttonXSpace' and reset each now row with 'intButtonX'
          //intButtonX = columnWidthLowHigh;       // New row X
          intButtonWidth = columnWidthLowHigh - columnReduce;        // First button width
          intButtonHeight = rowHeightLowHigh;         // First button height
          buttonXSpace = columnWidthLowHigh - columnReduce + 10;     // Plus space between button columns.
          // '10' is the space between buttons and includes the height of the button for 'buttonYSpace'.
          buttonYSpace = rowHeightLowHigh + 10;       // Plus space between button rows.
          //printf("currentWidthLowHigh: %d\n", currentWidthLowHigh);
          i = 1;
          k = 0;
          // Second 'while' to resize and move buttons continuously for padding. The previous conditionals are to
          // reset the arrangement and add 20 buttons. May or maynot have to resize buttons.
          while (i < numberButtons) {
            //printf("i: %d\n", i);
            //printf("k: %d\n", k);
            // 'k' is used to increment elements for 'buttonBorderXXYYOne[0] - [79]'.
            k = (i - 1) * 4;
            // Accounts for overflow since unsigned char range is 0-255.
            // Each int coordinate is represented with two sequential bytes in the char[].
            // The X or horizontal coordinate.
////////////////
            intButtonXPlusLow = intButtonXPlus;
            if (intButtonXPlus < 256) {
              intButtonXPlusLow = intButtonXPlus;
              intButtonXPlusHigh = 0;
            }
            else if (intButtonXPlus > 255 && intButtonXPlus < 511) {
              intButtonXPlusLow = intButtonXPlus - 255;
              intButtonXPlusHigh = 1;
            }
            else if (intButtonXPlus > 510 && intButtonXPlus < 766) {
              intButtonXPlusLow = intButtonXPlus - 510;
              intButtonXPlusHigh = 2;
            }
            else if (intButtonXPlus > 765 && intButtonXPlus < 1021) {
              intButtonXPlusLow = intButtonXPlus - 765;
              intButtonXPlusHigh = 3;
            }
            else if (intButtonXPlus > 1020 && intButtonXPlus < 1276) {
              intButtonXPlusLow = intButtonXPlus - 1020;
              intButtonXPlusHigh = 4;
            }
            else if (intButtonXPlus > 1275 && intButtonXPlus < 1531) {
              intButtonXPlusLow = intButtonXPlus - 1275;
              intButtonXPlusHigh = 5;
            }
            else if (intButtonXPlus > 1530 && intButtonXPlus < 1786) {
              intButtonXPlusLow = intButtonXPlus - 1530;
              intButtonXPlusHigh = 6;
            }
            else if (intButtonXPlus > 1785 && intButtonXPlus < 2041) {
              intButtonXPlusLow = intButtonXPlus - 1785;
              intButtonXPlusHigh = 7;
            }
            else if (intButtonXPlus > 2040 && intButtonXPlus < 2296) {
              intButtonXPlusLow = intButtonXPlus - 2040;
              intButtonXPlusHigh = 8;
            }
            else if (intButtonXPlus > 2295 && intButtonXPlus < 2551) {
              intButtonXPlusLow = intButtonXPlus - 2295;
              intButtonXPlusHigh = 9;
            }
            // Opcode '67' - button polyline
            buttonBorderOne[i][12] = intButtonXPlusLow;
            buttonBorderOne[i][13] = intButtonXPlusHigh;
            // Opcode '70' - button polygon
            buttonPolyfillOne[i][12] = intButtonXPlusLow;
            buttonPolyfillOne[i][13] = intButtonXPlusHigh;
            // overflow for 'screenSizeOne'
            // Opcode 76 - button text - division is a power of two and avoids a nested loop.
            // overflow for 'screenSizeOne'.
            buttonText1213 = intButtonXPlus + (intButtonWidth / 2) - 6;
            if (buttonText1213 < 256) {
              buttonTextOne[i][12] = buttonText1213;
              buttonTextOne[i][13] = 0;
            }
            else if (buttonText1213 > 255 && buttonText1213 < 511) {
              buttonTextOne[i][12] = buttonText1213 - 255;
              buttonTextOne[i][13] = 1;
            }
            else if (buttonText1213 > 510 && buttonText1213 < 766) {
              buttonTextOne[i][12] = buttonText1213 - 510;
              buttonTextOne[i][13] = 2;
            }
            else if (buttonText1213 > 765 && buttonText1213 < 1021) {
              buttonTextOne[i][12] = buttonText1213 - 765;
              buttonTextOne[i][13] = 3;
            }
            else if (buttonText1213 > 1020 && buttonText1213 < 1276) {
              buttonTextOne[i][12] = buttonText1213 - 1020;
              buttonTextOne[i][13] = 4;
            }
            else if (buttonText1213 > 1275 && buttonText1213 < 1531) {
              buttonTextOne[i][12] = buttonText1213 - 1275;
              buttonTextOne[i][13] = 5;
            }
            else if (buttonText1213 > 1530 && buttonText1213 < 1786) {
              buttonTextOne[i][12] = buttonText1213 - 1530;
              buttonTextOne[i][13] = 6;
            }
            else if (buttonText1213 > 1785 && buttonText1213 < 2041) {
              buttonTextOne[i][12] = buttonText1213 - 1785;
              buttonTextOne[i][13] = 7;
            }
            else if (buttonText1213 > 2040 && buttonText1213 < 2296) {
              buttonTextOne[i][12] = buttonText1213 - 2040;
              buttonTextOne[i][13] = 8;
            }
            else if (buttonText1213 > 2295 && buttonText1213 < 2551) {
              buttonTextOne[i][12] = buttonText1213 - 2295;
              buttonTextOne[i][13] = 9;
            }
            // Calculates the X limit border for the '40' buttons using the first width 'intButtonWidth' or 'buttonBorder[1][16]'.
            // Mouse click input is defined in the while (1) loop and formatted
            // as a 2 byte overflow since 'read()' uses 'char[]'.
            // overflow for 'screenSizeOne'
            if ((intButtonXPlus + intButtonWidth) < 256) {
              buttonBorderXXYYOne[k] = intButtonXPlus + intButtonWidth;
              buttonBorderXXYYOne[k + 1] = 0;
            }
            else if ((intButtonXPlus + intButtonWidth) > 255 && (intButtonXPlus + intButtonWidth) < 511) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 255;
              buttonBorderXXYYOne[k + 1] = 1;
            }
            else if ((intButtonXPlus + intButtonWidth) > 510 && (intButtonXPlus + intButtonWidth) < 766) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 510;
              buttonBorderXXYYOne[k + 1] = 2;
            }
            else if ((intButtonXPlus + intButtonWidth) > 765 && (intButtonXPlus + intButtonWidth) < 1021) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 765;
              buttonBorderXXYYOne[k + 1] = 3;
            }
            else if ((intButtonXPlus + intButtonWidth) > 1020 && (intButtonXPlus + intButtonWidth) < 1276) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 1020;
              buttonBorderXXYYOne[k + 1] = 4;
            }
            else if ((intButtonXPlus + intButtonWidth) > 1275 && (intButtonXPlus + intButtonWidth) < 1531) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 1275;
              buttonBorderXXYYOne[k + 1] = 5;
            }
            else if ((intButtonXPlus + intButtonWidth) > 1530 && (intButtonXPlus + intButtonWidth) < 1786) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 1530;
              buttonBorderXXYYOne[k + 1] = 6;
            }
            else if ((intButtonXPlus + intButtonWidth) > 1785 && (intButtonXPlus + intButtonWidth) < 2041) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 1785;
              buttonBorderXXYYOne[k + 1] = 7;
            }
            else if ((intButtonXPlus + intButtonWidth) > 2040 && (intButtonXPlus + intButtonWidth) < 2296) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 2040;
              buttonBorderXXYYOne[k + 1] = 8;
            }
            else if ((intButtonXPlus + intButtonWidth) > 2295 && (intButtonXPlus + intButtonWidth) < 2551) {
              buttonBorderXXYYOne[k] = (intButtonXPlus + intButtonWidth) - 2295;
              buttonBorderXXYYOne[k + 1] = 9;
            }

//////////////

            // The Y or vertical coordinate is calculated identical to the X.
            if (intButtonY < 256) {
              // Opcode 67 - polyline button.
              buttonBorderOne[i][14] = intButtonY;
              buttonBorderOne[i][15] = 0;
              // Opcode 70 - polygon fill.
              buttonPolyfillOne[i][14] = intButtonY;
              buttonPolyfillOne[i][15] = 0;
              // Opcode 76 - button text - division is a power of two and avoids a nested loop.
              // Overflow since it's adding half the length of the 'intButtonHeight'.
              buttonText1415 = intButtonY + (intButtonHeight / 2) + 6;
              if (buttonText1415 > 255) {
                buttonTextOne[i][14] = buttonText1415 - 255;
                buttonTextOne[i][15] = 1;
              }
              else {
                buttonTextOne[i][14] = buttonText1415;
                buttonTextOne[i][15] = 0;
              }
            }
            else {
              intButtonYRemainder = intButtonY % 256;
              intButtonYDivision = intButtonY / 256;
              // Opcode 67 - polyline button.
              buttonBorderOne[i][14] = intButtonYRemainder;
              buttonBorderOne[i][15] = intButtonYDivision;
              // Opcode 70 - polygon fill.
              buttonPolyfillOne[i][14] = intButtonYRemainder;
              buttonPolyfillOne[i][15] = intButtonYDivision;
              // Opcode 76 - button text - division is a power of two and avoids a nested loop.
              // Overflow since it's adding half the length of the 'intButtonHeight'.
              buttonText1415 = intButtonYRemainder + (intButtonHeight / 2) + 6;
              if (buttonText1415 > 255) {
                buttonTextOne[i][14] = buttonText1415 - 255;
                buttonTextOne[i][15] = intButtonYDivision + 1;
              }
              else {
                buttonTextOne[i][14] = buttonText1415;
                buttonTextOne[i][15] = intButtonYDivision;
              }
            }

////////////////////////

            //printf("high\nx buttonBorderXXYYOne[%d]: %d buttonBorderXXYYOne[%d+1]: %d\n", k, buttonBorderXXYYOne[k], k, buttonBorderXXYYOne[k+1]);
            // Calculates the Y limit border for the '20' buttons using the dimensions plus the first height 'intButtonHeight' or 'buttonBorderOne[1][16]'.
            if ((buttonBorderOne[i][14] + intButtonHeight) > 256) {
              buttonBorderYDivision = (buttonBorderOne[i][14] + intButtonHeight) / 256;
              buttonBorderYRemainder = (buttonBorderOne[i][14] + intButtonHeight) % 256;
              buttonBorderY14 = buttonBorderYRemainder;
              buttonBorderY15 = buttonBorderOne[i][15] + buttonBorderYDivision;
            }
            else {
              buttonBorderY14 = buttonBorderOne[i][14] + intButtonHeight;
              buttonBorderY15 = buttonBorderOne[i][15];
            }
            buttonBorderXXYYOne[k + 2] = buttonBorderY14;
            buttonBorderXXYYOne[k + 3] = buttonBorderY15;
            //printf("y buttonBorderXXYYOne[%d+2]: %d buttonBorderXXYYOne[%d+3]: %d\n\n", k, buttonBorderXXYYOne[k+2], k, buttonBorderXXYYOne[k+3]);
            // Assign default values from 0-19 excluding 12-15 since those were previously calculated.
            buttonBorderOne[i][0] = 67;
            buttonBorderOne[i][1] = 0;
            buttonBorderOne[i][2] = 0b00000101;       // '5' Request length ( n / 4)
            buttonBorderOne[i][3] = 0;
            buttonBorderOne[i][4] = windowID.one;
            buttonBorderOne[i][5] = windowID.two;
            buttonBorderOne[i][6] = windowID.three;
            buttonBorderOne[i][7] = windowID.four;
            buttonBorderOne[i][8] = gcID.one;
            buttonBorderOne[i][9] = gcID.two;
            buttonBorderOne[i][10] = gcID.three;
            buttonBorderOne[i][11] = gcID.four;
            //              12
            //              13
            //              14
            //              15
            buttonBorderOne[i][16] = intButtonWidth;
            buttonBorderOne[i][17] = 0;
            buttonBorderOne[i][18] = intButtonHeight;
            buttonBorderOne[i][19] = 0;
            // Opcode 76 (imageText8) write text
            buttonTextOne[i][0] = 74;
            buttonTextOne[i][1] = 0;
            buttonTextOne[i][2] = 5;
            buttonTextOne[i][3] = 0;
            buttonTextOne[i][4] = windowID.one;
            buttonTextOne[i][5] = windowID.two;
            buttonTextOne[i][6] = windowID.three;
            buttonTextOne[i][7] = windowID.four;
            buttonTextOne[i][8] = gcID.one + gcIDTwo;
            buttonTextOne[i][9] = gcID.two;
            buttonTextOne[i][10] = gcID.three;
            buttonTextOne[i][11] = gcID.four;
            //            12
            //            13
            //            14
            //            15
            buttonTextOne[i][16] = 1;                    // length of the string
            buttonTextOne[i][17] = 0;                    // horizontal shift between characters
            buttonTextOne[i][18] = charButtonTextOne[i-1];  // The text strings (STRING8).
            buttonTextOne[i][19] = 0;
            // Opcode 70 'buttonPolyfillOne'
            buttonPolyfillOne[i][0] = 70;             // polyFillRectangle
            buttonPolyfillOne[i][1] = 0;
            buttonPolyfillOne[i][2] = 0b00000101;     // '5' Request length ( n / 4)
            buttonPolyfillOne[i][3] = 0;
            // Target Window ID
            buttonPolyfillOne[i][4] = windowID.one;
            buttonPolyfillOne[i][5] = windowID.two;
            buttonPolyfillOne[i][6] = windowID.three;
            buttonPolyfillOne[i][7] = windowID.four;
            buttonPolyfillOne[i][8] = gcID.one + gcIDFour;
            buttonPolyfillOne[i][9] = gcID.two;
            buttonPolyfillOne[i][10] = gcID.three;
            buttonPolyfillOne[i][11] = gcID.four;
            //                12
            //                13
            //                14
            //                15
            // Width
            buttonPolyfillOne[i][16] = intButtonWidth;
            buttonPolyfillOne[i][17] = 0;
            // Height
            buttonPolyfillOne[i][18] = intButtonHeight;
            buttonPolyfillOne[i][19] = 0;
            // Buttons 0 through 'numberButtons' space is incremented.
            // The last button space is from the edge of the window defined in Opcode 1.
            if (i < numberButtons) {
              intButtonXPlus = intButtonXPlus + buttonXSpace;
            }
            //printf("i: %d  buttonBorderOne[i][12] %d, buttonBorderOne[i][13] %d, buttonBorderOne[i][14] %d, buttonBorderOne[i][15] %d\n", i, buttonBorderOne[i][12], buttonBorderOne[i][13], buttonBorderOne[i][14], buttonBorderOne[i][15]);
            // Uses the remainder to start a new row based on 'buttonColumns'.
            if ((i % buttonColumns == 0) && (i != 0)) {
              //printf("\n");
              intButtonXPlus = intButtonX;
              intButtonY = intButtonY + buttonYSpace;
            }
            //printf("i: %d k: %d\n", i, k);
            //printf("i %d  intButtonXPlus %d  intButtonY %d\n", i, intButtonXPlus, intButtonY);
            i++;
          }
          // 6) 67 'borderRectangle' - rectangle outline.
          // Width of the text input window for 'textPolyfill' and 'textBorder'.
          //windowLowWidth;      74
          //windowHighWidth;      1

          // Avoids division (and heap memory with binary conversion) using the right most x coordinate (right most button x plus width)...->       subtracted by the left most x coordinate.
          textButtonLowPlus = ( ( buttonBorderOne[40][12] + (buttonBorderOne[40][13] * 255) + buttonBorderOne[40][16] + (buttonBorderOne[40][17] * 255) ) - (buttonBorderOne[1][12] + (buttonBorderOne[1][13] * 255) ) );
          // Overflow to 'textButtonHighWidth' if the new padded sum exceeds 255.
          if (textButtonLowPlus < 256) {
            textButtonLowWidth = textButtonLowPlus;
            textButtonHighWidth = 0;
          }
          else if (textButtonLowPlus > 255 && textButtonLowPlus < 511) {
            textButtonLowWidth = textButtonLowPlus - 255;
            textButtonHighWidth = 1;
          }
          else if (textButtonLowPlus > 510 && textButtonLowPlus < 766) {
            textButtonLowWidth = textButtonLowPlus - 510;
            textButtonHighWidth = 2;
          }
          else if (textButtonLowPlus > 765 && textButtonLowPlus < 1021) {
            textButtonLowWidth = textButtonLowPlus - 765;
            textButtonHighWidth = 3;
          }
          else if (textButtonLowPlus > 1020 && textButtonLowPlus < 1276) {
            textButtonLowWidth = textButtonLowPlus - 1020;
            textButtonHighWidth = 4;
          }
          else if (textButtonLowPlus > 1275 && textButtonLowPlus < 1531) {
            textButtonLowWidth = textButtonLowPlus - 1275;
            textButtonHighWidth = 5;
          }
          else if (textButtonLowPlus > 1530 && textButtonLowPlus < 1786) {
            textButtonLowWidth = textButtonLowPlus - 1530;
            textButtonHighWidth = 6;
          }
          else if (textButtonLowPlus > 1785 && textButtonLowPlus < 2041) {
            textButtonLowWidth = textButtonLowPlus - 1785;
            textButtonHighWidth = 7;
          }
          else if (textButtonLowPlus > 2040 && textButtonLowPlus < 2296) {
            textButtonLowWidth = textButtonLowPlus - 2040;
            textButtonHighWidth = 8;
          }
          else if (textButtonLowPlus > 2295 && textButtonLowPlus < 2551) {
            textButtonLowWidth = textButtonLowPlus - 2295;
            textButtonHighWidth = 9;
          }

          //buttonBorderOne[40][12] + (buttonBorderOne[40][13] * 255) + buttonBorderOne[40][16] + (buttonBorderOne[40][17] * 255)
          // Opcode 70 - input and display fill.
          textPolyfill[16] = textButtonLowWidth;
          textPolyfill[17] = textButtonHighWidth;
          textPolyfillWrite = write(sock, textPolyfill, sizeof(textPolyfill));
          textBorder[16] = textButtonLowWidth;
          textBorder[17] = textButtonHighWidth;
          //printf("    right most  x %d\n", buttonBorderOne[40][12] + (buttonBorderOne[40][13] * 255) + buttonBorderOne[40][16] + (buttonBorderOne[40][17] * 255));
          //printf("  new border %d\n", intButtonXPlusLow + (intButtonXPlusHigh * 255) + intButtonWidth);
          //printf("      textBorder  x %d\n", textBorder[12] + (textBorder[13] * 255) + textBorder[16] + (textBorder[17] * 255));
          textBorderWrite = write(sock, textBorder, sizeof(textBorder));
///////////////

          j = 0;
          i = 1;
          while (i < numberButtons) {
            j = 0;
            while (j < sizeof(subsetButtonBorder)) {
              // Opcode 67 polyline button, 70 polygon button, 76 button text.
              subsetButtonBorder[j] = buttonBorderOne[i][j];
              subsetButtonPolyfill[j] = buttonPolyfillOne[i][j];
              subsetButtonText[j] = buttonTextOne[i][j];
              //printf("subsetbuttonBorder[%d][%d]:  %d\n", i, j, subsetButtonBorder[j]);
              j++;
            }
            //printf("\n");
            // Opcode 67 polyline button, 70 polygon button, 76 button text.

// eventCode 22
// screenSizeOne
            buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
            borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
            buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
            i++;
          }








///////////////////
          // Multiple character per button. 'EventCode == 22'.
          // 'j' is the hovered button, 'k' is the first button 'j' - 8, and 'm' is the end button 'j' + 8 (numberColumns).
          // Worst case time complexity is 0(n) the size of the multiple text buttons.
          // 'ii' iterates the buttons and starts at '1' like 'j', 'k', and the button char[].
          m = numberButtons;     // 40 + 1
          k = 1; // Starting button '1'
          ii = 1;
          // Start of the character list uses button count 'm' to stop.
          i = 0;
          // End of the character list uses button count 'm' to stop.
          n = 0;
          // 'iii' is used to check if the starting button 'i' has been set.
          iii = 0;
          // 'iv' used to check if the first char has been 'write()'.
          iv = 0;
          // Length of the word.
          buttonText12XCountStartIterator = 1;
          previousCoordinateIterator = 0;
          subsetButtonPolyfill[8] = gcID.one + gcIDFour;
          // 'charMultiButtonTextOne[n]' has a space delimiter ' ' and a space ' ' for each single char button until the next multiple text button.
            // skips the last 12 buttons
          while (charMultiButtonTextOne[n] != '\0') {

// Step 2.4 'write()' the previous button's char[1-...n] with [ii-1] 'buttonTextOneStartCoordinate' after
// step 2.3 that determines the first char[ii] coordinates. Overflow for 255+10 = 265, 275... etc.
if (buttonTextOne12XStartCoordinate > 255) {
  buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate - 255;
  buttonTextOne13XStartCoordinate = buttonTextOne13XStartCoordinate + 1;
}

            // Step 2.0
            // End of the multiple character loop when 'ii' equals 'm+1' or the end of the 'char[]'.
            //printf("ii %d m %d     iv %d\n", ii, m, iv);
            if ((ii == m+2) || (n == (sizeof(charMultiButtonTextOne) - 1))) {
              n++;
              break;
            }
            // Step 2.2 (After 'Step 0' below).
            // For the starting button 'k'.
            // Starting char 'i' based on incrementing char 'n' when incrementing button 'ii' = starting button 'k'.
            if (ii == k && iii == 0) {
              // Single character buttons are 'n', multiple character buttons are 'n-1'.
              if (charMultiButtonTextOne[n] == ' ' && charMultiButtonTextOne[n-1] == ' ') {
                i = n;
              }
              // First button doesn't have any spaces before. Button words after single character are also 'n'.
              else if (ii == 1 || ii == 9 || ii == 17 || ii == 25 || ii == 32) {
                i = n;
              }
              else { // charMultiButtonTextOne[n] != ' '
                i = n+1;
              }
              // 'iii' is a check that indicates 'i' has been set.
              iii = 1;
            }
            // Step 2.4
            // 'write()' characters from 'charMultiButtonTextOne[n]' '.1,2,...n' and skip the '0' char since it's written in 'Step 2.3'.
            if (iv == 1) {
              // Current button 'ii' - 8 'k' text first letter 'n' minus the word length 'previousCoordinateIterator'.
              if (k == 1 || k == 9 || k == 17 || k == 25 || k == 32) {
                nn = (n+1) - previousCoordinateIterator;
              }
              else {
                nn = n+1 - previousCoordinateIterator;
              }
//////////////////
              // Character 'nn' is not a space'.
              if (charMultiButtonTextOne[nn] != ' ') {
                subsetButtonText[12] = buttonTextOne12XStartCoordinate;
                subsetButtonText[13] = buttonTextOne13XStartCoordinate;
                subsetButtonText[14] = buttonTextOne[ii-1][14];
                subsetButtonText[15] = buttonTextOne[ii-1][15];
                //printf("char[%d] n-iter %d  %c\n", i, nn, charMultiButtonTextOne[nn]);
                subsetButtonText[18] = charMultiButtonTextOne[nn];

                charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                //printf("  ii-1 %d nn %d len %d, char %c, 1stLowCoord %d hiCoord %d\n", ii-1, nn, previousCoordinateIterator, charMultiButtonTextOne[nn], subsetButtonText[12], subsetButtonText[13]);
                //printf("         inner buttons previous  1stLowCoord %d hiCoord %d\n", buttonTextOne[ii-1][12], buttonTextOne[ii-1][13]);
                // Increment the character 'buttonTextOne12XStartCoordinate'+ 10
                buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + buttonTextOne12XIncrementor;
              }
              if (charMultiButtonTextOne[nn] == ' ') {
                iv = 0;
              }
            }


            // Step 2.3
            // Length of the button word and first char 'write()'.
              // todo without the first button.
              // todo first row > 1 is -10 for each word
            if (iii == 1 && charMultiButtonTextOne[n] != ' ') {
              // Halts 'buttonText12XCountStartIterator' from iterating.
              // 'ii != m+1' prevents new button char 'write()'.
              // The 'break' at the start of the loop when 'ii == m+2' allows 'm' button text
              // to finish 'write()' when 'm+1' since the starting coordinate requires
              // word length from this conditional but would over'write()' the next button without 'ii != m+1'.
              if (charMultiButtonTextOne[n+1] == ' ' && iv == 0 && ii != m+1) {
                // Changes the button fill to the original color.
                //subsetButtonPolyfill[8] = gcID.one + gcIDFour;
                subsetButtonPolyfill[12] = buttonPolyfillOne[ii][12];
                subsetButtonPolyfill[13] = buttonPolyfillOne[ii][13];
                subsetButtonPolyfill[14] = buttonPolyfillOne[ii][14];
                subsetButtonPolyfill[15] = buttonPolyfillOne[ii][15];
                subsetButtonPolyfill[16] = buttonPolyfillOne[ii][16];
                subsetButtonPolyfill[17] = buttonPolyfillOne[ii][17];
                subsetButtonPolyfill[18] = buttonPolyfillOne[ii][18];
                subsetButtonPolyfill[19] = buttonPolyfillOne[ii][19];

// screenSizeOne eventCode 22
  // multiple character words

//                buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
  //              borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));

////////////////

                // 'write()' the first 'charMultiButtonTextOne'.
                // Determine the button 'ii' first coordinate offset.
                // 'ii' is increased after this conditional in 'Step 0' thereforthly the 'write()' is '[ii-1]'.
                if (buttonText12XCountStartIterator == 4) {                         // 4 char   previousCoordinateIterator
                  buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[2]; // -15
                  buttonTextOne13XStartCoordinate = buttonTextOne[ii][13];
                }
                else if (buttonText12XCountStartIterator == 3) {                    // 3 char
                  buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[1]; // -10
                  buttonTextOne13XStartCoordinate = buttonTextOne[ii][13];
                }
                else if (buttonText12XCountStartIterator == 2) {                    // 2 char
                  buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[0]; // -5
                  buttonTextOne13XStartCoordinate = buttonTextOne[ii][13];
                }
                if (buttonTextOne12XStartCoordinate < 0) {
                  buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + 255;
                  buttonTextOne13XStartCoordinate = buttonTextOne[ii][13] - 1;
                }
                subsetButtonText[12] = buttonTextOne12XStartCoordinate;
                subsetButtonText[13] = buttonTextOne13XStartCoordinate;
                //printf("ii %d len %d 1stLowCoord %d hiCoord %d\n", ii, buttonText12XCountStartIterator, buttonTextOne12XStartCoordinate, buttonTextOne[ii][13]);
                subsetButtonText[14] = buttonTextOne[ii][14];
                subsetButtonText[15] = buttonTextOne[ii][15];
                // Current button 'ii' - 8 'k' text first letter 'n' minus the word length 'buttonText12XCountStartIterator'.
                if (k == 1 || k == 9 || k == 17 || k == 25 || k == 32) {
                  nn = (n+1) - buttonText12XCountStartIterator;
                }
                else {
                  nn = (n+1) - buttonText12XCountStartIterator;
                }
                //printf("    char[%d] %c    x %d %d\n", ii, charMultiButtonTextOne[nn], subsetButtonText[12], subsetButtonText[13]);
                subsetButtonText[18] = charMultiButtonTextOne[nn];
                charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                // Increment the first character 'buttonTextOne12XStartCoordinate'+ 10
                buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + buttonTextOne12XIncrementor;

                // 'iv' is used to check if the first 'charMultiButtonTextOne[n]' is 'write()'.
                iv = 1;

                // Reuse 'buttonText12XCountStartIterator' since the button count 'ii' is iterated after this conditional.
                previousCoordinateIterator = buttonText12XCountStartIterator;
                // Reset buttonText12XCountStartIterator
                buttonText12XCountStartIterator = 0;
              }
              // Word length iterator.
              buttonText12XCountStartIterator++;
            }
            //printf("button %d strt %d    strt chr[%d] %c char[%d] %c", ii, k, i, charMultiButtonTextOne[i], n, charMultiButtonTextOne[n]);
            // Step 2.1
            // Counts the multiple char buttons.
            if (charMultiButtonTextOne[n] != ' ') {
              // 'ii' is the button count.
              if (charMultiButtonTextOne[n+1] == ' ') {
                ii++;
              }
            }
            // Counts the single char buttons.
            else if (charMultiButtonTextOne[n-1] == ' ' && charMultiButtonTextOne[n] == ' ') {
              //subsetButtonPolyfill[8] = gcID.one + gcIDFour;
              subsetButtonPolyfill[12] = buttonPolyfillOne[ii][12];
              subsetButtonPolyfill[13] = buttonPolyfillOne[ii][13];
              subsetButtonPolyfill[14] = buttonPolyfillOne[ii][14];
              subsetButtonPolyfill[15] = buttonPolyfillOne[ii][15];
              subsetButtonPolyfill[16] = buttonPolyfillOne[ii][16];
              subsetButtonPolyfill[17] = buttonPolyfillOne[ii][17];
              subsetButtonPolyfill[18] = buttonPolyfillOne[ii][18];
              subsetButtonPolyfill[19] = buttonPolyfillOne[ii][19];



// right side buttons appear eventCode == 22
// screenSizeOne  single char[]
//             buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
//              borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
              // 'write()' the single characters.
              subsetButtonText[12] = buttonTextOne[ii][12];
              subsetButtonText[13] = buttonTextOne[ii][13];
              subsetButtonText[14] = buttonTextOne[ii][14];
              subsetButtonText[15] = buttonTextOne[ii][15];
              subsetButtonText[16] = buttonTextOne[ii][16];
              subsetButtonText[17] = buttonTextOne[ii][17];
              subsetButtonText[18] = buttonTextOne[ii][18];
              subsetButtonText[19] = buttonTextOne[ii][19];
              buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
              ii++;
            }
            n++;
          } // Closes the 'charMultiButtonTextOne[n]' loop.



////////////////








          // 'write()' 'charKeyInput' when the screen is reset.
          // Space between characters.
          j = 10;
          // The starting offset is subtracted from the coordinates for the first character and
          // is the number of characters in the array 'charKeyInput[intKeyInputIterator]' multiplied
          // by the space between characters 'j'.
          // If the only character is '0', there is more padding.
          if (intKeyInputIterator == 0 && charKeyInput[intKeyInputIterator] == '0') {
            k = (j * (intKeyInputIterator + 1));
          }
          // Otherwise the loop tries to 'write()' the null-terminator.
          else {
            k = (j * (intKeyInputIterator));
          }
          i = 0;
          while (charKeyInput[i] != '\0') {
            //printf("no overflow: %d\n", (textBorder[12] - 5 + textBorder[16] - k) + j);
            // Overflow for the x coordinate.
            // '-15' is an arbitrary number to make the text fit in the box.
            if ( ((textBorder[12] - 15 + textBorder[16] - k) + j ) > 255) {
              // (low X coordinate - 15 (padding) + low width + 'j' for space) - 255
              keyInputText[12] = ( (textBorder[12] - 15 + textBorder[16] - k) + j) - 255;
              // (high X coordiante + high width) + 1 (the larger overflow represents '255').
              keyInputText[13] = textBorder[13] + textBorder[17] + 1;
            }
            else {
              // low X coordinate - 15 (padding) + low width + 'j' for space
              keyInputText[12] = (textBorder[12] - 15 + textBorder[16] - k) + j;
              // high X coordiante + high width
              keyInputText[13] = textBorder[13] + textBorder[17];
            }
            // '-15' is an arbitrary number to make the text fit in the box.
            previousKeyInput12 = (textBorder[12] - 15 + textBorder[16] - k) + j;
            previousKeyInput13 = textBorder[13] + textBorder[17];
            // Overflow for the decreasing x coordinate.
            if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
              keyInputText[12] = previousKeyInput12 - 255;
              keyInputText[13] = previousKeyInput13 + 1;
            }
            else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
              keyInputText[12] = previousKeyInput12;
              keyInputText[13] = previousKeyInput13;
            }
            else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
              keyInputText[12] = previousKeyInput12 + 255;
              keyInputText[13] = previousKeyInput13 - 1;
            }
            else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
              keyInputText[12] = previousKeyInput12 + 510;
              keyInputText[13] = previousKeyInput13 - 2;
            }
            else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
              keyInputText[12] = previousKeyInput12 + 765;
              keyInputText[13] = previousKeyInput13 - 3;
            }
            else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
              keyInputText[12] = previousKeyInput12 + 1020;
              keyInputText[13] = previousKeyInput13 - 4;
            }
            else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
              keyInputText[12] = previousKeyInput12 + 1275;
              keyInputText[13] = previousKeyInput13 - 5;
            }
            else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
              keyInputText[12] = previousKeyInput12 + 1530;
              keyInputText[13] = previousKeyInput13 - 6;
            }
            else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
              keyInputText[12] = previousKeyInput12 + 1785;
              keyInputText[13] = previousKeyInput13 - 7;
            }
            else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
              keyInputText[12] = previousKeyInput12 + 2040;
              keyInputText[13] = previousKeyInput13 - 8;
            }
            else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
              keyInputText[12] = previousKeyInput12 + 2295;
              keyInputText[13] = previousKeyInput13 - 9;
            }
            // 'write()' if the text coordinate is greater than the left most text window boundary. 3
            // Left most text window boundary.
            if ((keyInputText[13] > textBorder[13]) || (keyInputText[13] == textBorder[13] && keyInputText[12] >= textBorder[12]) ) {
              //printf("char[%d] %c\n", i, charKeyInput[i]);
              //printf("  keyInputText[12] %d  keyInputText[13] %d\n", keyInputText[12], keyInputText[13]);
              // The text string.
              keyInputText[18] = charKeyInput[i];
              keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
            }
            else {
              //printf("  charSkip\n");
              // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
              //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
              charSkip = 0;
              //printf("  not writtenchar[%d * %d] %c\n", i, charSkip, charKeyInput[i]);
            }
            i++;
            // Space incrementer.
            j = j + 10;
          }
          // Increments for the next character in the input window.
          //intKeyInputIterator++;


        }
        // Switch to 2.) screen
        else if (screenCheckWidthTwo == 1) {
          // Clear the window with opcode 61.
          clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
          printf("Resized buttons to 2.)\n");
        }
      }
      // The 'keyInputX11' indicates the keyboard has been pressed.
      //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
      //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
      else if (eventCode == 2) {
        // Physical key matrix index for the X11 server.
        keyInputX11 = responseWindowInput[1];
        //printf("keyInputX11 = %d\n", keyInputX11);
        // Change to hardware key integers to ASCII integers.
        // Escapes the program.
        if (keyInputX11 == 9) {
          printf("esc\n");
          free(charKeyInput);
          break;
        }

        //printf("keyboard  keyInputX11: %d  charSkip: %d\n", keyInputX11, charSkip);

        // Removes one or all of the characters.
        //     Backspace      or      clear    'c'
        if (keyInputX11 == 22 || keyInputX11 == 54) {
          //printf("  2 delete charSkip %d\n", charSkip);
          charSkip = 1;
        }
        // If the input text window is full, skip until 'Backspace' or 'c' clear.
        if (charSkip == 0) {
          continue;
        }



        // Digits 1-9, 0. 'keyInput' is the ASCII character integer.
        // 1
        if (keyInputX11 == 10) {
          keyInput = 49;
          //printf("keyInput = %c\n", keyInput);
        }
        // 2
        else if (keyInputX11 == 11) {
          keyInput = 50;
          //printf("keyInput = %c\n", keyInput);
        }
        // 3
        else if (keyInputX11 == 12) {
          keyInput = 51;
          //printf("keyInput = %c\n", keyInput);
        }
        // 4
        else if (keyInputX11 == 13) {
          keyInput = 52;
          //printf("keyInput = %c\n", keyInput);
        }
        // 5
        else if (keyInputX11 == 14) {
          keyInput = 53;
          //printf("keyInput = %c\n", keyInput);
        }
        // 6
        else if (keyInputX11 == 15) {
          keyInput = 54;
          //printf("keyInput = %c\n", keyInput);
        }
        // 7
        else if (keyInputX11 == 16) {
          keyInput = 55;
          //printf("keyInput = %c\n", keyInput);
        }
        // Right 'Shift' or Left 'Shift' and '8' : '*'
        else if (keyInputX11 == 17 && (previousKeyInputX11 == 62 || previousKeyInputX11 == 50)) {
          keyInput = 42;
          //printf("keyInput = %c\n", keyInput);
          previousKeyInputX11 = 0;
        }
        // 8
        else if (keyInputX11 == 17) {
          keyInput = 56;
          //printf("keyInput = %c\n", keyInput);
        }
        // Right or Left 'Shift' and '9' = '('
        else if (keyInputX11 == 18 && (previousKeyInputX11 == 62 || previousKeyInputX11 == 50) ) {
          keyInput = 40;
          printf("  keyInput = %d\n", keyInput);
          //previousKeyInputX11 = 0;
        }
        // 9
        else if (keyInputX11 == 18) {
          keyInput = 57;
          //printf("keyInput = %c\n", keyInput);
        }
        // Right or Left 'Shift' and '0' = ')'
        else if (keyInputX11 == 19 && (previousKeyInputX11 == 62 || previousKeyInputX11 == 50)) {
          keyInput = 41;
          printf("keyInput = %d\n", keyInput);
          //previousKeyInputX11 = 0;
        }
        // 0
        else if (keyInputX11 == 19) {
          keyInput = 48;
          //printf("keyInput = %c\n", keyInput);
        }
        // -
        else if (keyInputX11 == 20) {
          keyInput = 45;
          //printf("keyInput = %c\n", keyInput);
        }
        // Right 'Shift' or Left 'Shift' and '=' : '+'
        else if (keyInputX11 == 21 && (previousKeyInputX11 == 62 || previousKeyInputX11 == 50) ) {
          keyInput = 43;
          //printf("previousKeyInputX11 = 'Shift' %d && keyInput = '=' %d ('+')\n", previousKeyInputX11, keyInputX11);
        }
        // '=' or 'Enter' assigns 'keyInput' as the ASCII for '='.
        else if (keyInputX11 == 21 || keyInputX11 == 36) {
          keyInput = 61;
          //printf("keyInput = %c\n", keyInput);
        }
        /*
        // 'Backspace' has more complicated logic below.
        else if (keyInputX11 == 22) {
          keyInput = 'Backspace';
          printf("keyInput = %c\n", keyInput);
        }
        // Tab
        else if (keyInputX11 == 23) {
          keyInput = ;
          printf("keyInput = %c\n", keyInput);
        }
        */
          // todo
          // Q-M for A-Z capital letters
        // q-> m for a-z
        // q
        else if (keyInputX11 == 24) {
          keyInput = 113;
          printf("keyInput = %c\n", keyInput);
        }
        // w
        else if (keyInputX11 == 25) {
          keyInput = 119;
          printf("keyInput = %c\n", keyInput);
        }
        // e
        else if (keyInputX11 == 26) {
          keyInput = 101;
          printf("keyInput = %c\n", keyInput);
        }
        // r
        else if (keyInputX11 == 27) {
          keyInput = 114;
          printf("keyInput = %c\n", keyInput);
        }
        // t
        else if (keyInputX11 == 28) {
          keyInput = 116;
          printf("keyInput = %c\n", keyInput);
        }
        // y
        else if (keyInputX11 == 29) {
          keyInput = 121;
          printf("keyInput = %c\n", keyInput);
        }
        // u
        else if (keyInputX11 == 30) {
          keyInput = 117;
          printf("keyInput = %c\n", keyInput);
        }
        // i
        else if (keyInputX11 == 31) {
          keyInput = 105;
          printf("keyInput = %c\n", keyInput);
        }
        // o
        else if (keyInputX11 == 32) {
          keyInput = 111;
          printf("keyInput = %c\n", keyInput);
        }
        // p
        else if (keyInputX11 == 33) {
          keyInput = 112;
          printf("keyInput = %c\n", keyInput);
        }

        /*
        // Left '['
        else if (keyInputX11 == 34) {
          //keyInput = ;
          printf("keyInput = %c\n", keyInput);
        }
        // Right ']'
        else if (keyInputX11 == 35) {
          //keyInput = ;
          printf("keyInput = %c\n", keyInput);
        }
        // 'Enter;
        else if (keyInputX11 == 36) {
          //keyInput = ;
          printf("keyInput = %c\n", keyInput);
        }
        // Left 'ctrl'
        else if (keyInputX11 == 37) {
          //keyInput = ;
          printf("keyInput = %c\n", keyInput);
        }
        *////////////////////
        // a
        else if (keyInputX11 == 38) {
          keyInput = 97;
          printf("keyInput = %c\n", keyInput);
        }
        // s
        else if (keyInputX11 == 39) {
          keyInput = 115;
          printf("keyInput = %c\n", keyInput);
        }
        // d
        else if (keyInputX11 == 40) {
          keyInput = 100;
          printf("keyInput = %c\n", keyInput);
        }
        // f
        else if (keyInputX11 == 41) {
          keyInput = 102;
          printf("keyInput = %c\n", keyInput);
        }
        // g
        else if (keyInputX11 == 42) {
          keyInput = 103;
          printf("keyInput = %c\n", keyInput);
        }
        // h
        else if (keyInputX11 == 43) {
          keyInput = 104;
          printf("keyInput = %c\n", keyInput);
        }
        // j
        else if (keyInputX11 == 44) {
          keyInput = 106;
          printf("keyInput = %c\n", keyInput);
        }
        // k
        else if (keyInputX11 == 45) {
          keyInput = 107;
          printf("keyInput = %c\n", keyInput);
        }
        // l
        else if (keyInputX11 == 46) {
          keyInput = 108;
          printf("keyInput = %c\n", keyInput);
        }
        /*
        else if (keyInputX11 == 47) {
          //keyInput = ;
          printf("keyInput = %c\n", keyInput);
        }
        else if (keyInputX11 == 48) {
          //keyInput = ;
          printf("keyInput = %c\n", keyInput);
        }
        else if (keyInputX11 == 49) {
          //keyInput = ;
          printf("keyInput = %c\n", keyInput);
        }
        // Left 'Shift'
        else if (keyInputX11 == 50) {
          //keyInput = ;
          printf("keyInput = %c\n", keyInput);
        }
        else if (keyInputX11 == 51) {
          //keyInput = ;
          printf("keyInput = %c\n", keyInput);
        }
        *//////////////////////////////
        // z
        else if (keyInputX11 == 52) {
          keyInput = 122;
          printf("keyInput = %c\n", keyInput);
        }
        // x
        else if (keyInputX11 == 53) {
          keyInput = 120;
          printf("keyInput = %c\n", keyInput);
        }
        // c
        else if (keyInputX11 == 54) {
          keyInput = 99;
          //charKeyInput = malloc(255 * sizeof(char));
          intKeyInputIterator = 0;
          printf("keyInput = %c\n", keyInput);
        }
        // v
        else if (keyInputX11 == 55) {
          keyInput = 118;
          printf("keyInput = %c\n", keyInput);
        }
        // b
        else if (keyInputX11 == 56) {
          keyInput = 98;
          printf("keyInput = %c\n", keyInput);
        }
        // n
        else if (keyInputX11 == 57) {
          keyInput = 110;
          printf("keyInput = %c\n", keyInput);
        }
        // m
        else if (keyInputX11 == 58) {
          keyInput = 109;
          printf("keyInput = %c\n", keyInput);
        }

        //printf("charKeyInput: %s  intKeyInputIterator  %d\n", charKeyInput, intKeyInputIterator);
        // ASCII 'keyInput' is sent to 'charKeyInput[]' for the text input window and history window.
        buttonPressCheck = 1;
        // Left or Right 'Shift' doesn't change 'keyInput' and use 'keyInputX11'.
          // This might cause issues later since ASCII '62' is '>' and '50' is decimal '2' but is mostly
          // avoided since there are two variables for keyboard hardware decimal 'keyInputX11' (used in the
          // conditionals) and ASCII 'keyInput' for the 'charKeyInput[]' array that constructs the 'write()' text packet.
        // Otherwise the 'keyInput' uses the 'ASCII'.

        // Shift and 'keyInput' two button combination set 'previousKeyInputX11' as
        // '0' to avoid writing '(' instead of '9' on the next keyboard press.
        if (keyInput == 41 || keyInput == 42 || keyInput == 43 || keyInput == 61) {
          previousKeyInputX11 = 0;
        }
        if (keyInputX11 == 62) {
          previousKeyInputX11 = 62;
          continue;
        }
        else if (keyInputX11 == 50) {
          previousKeyInputX11 = 50;
          continue;
        }
        else {
          previousKeyInputX11 = keyInput;
        }
      }
      //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
      //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
      // The coordinate borders for the buttons via mouse input.
      else if (eventCode == 4) {
        // ButtonPress (Mouse click) occurred.
        // Right handed: 1 = Left Click, 2 = Middle, 3 = Right
        //               4 = up scroll wheel 5 = down scroll wheel

        // "The Modifier State (Bytes 28–29): This is a 16-bit bitmask
          // showing what keys were held while scrolling. For example,
          // scrolling while holding Ctrl (often used for zooming) alters these bytes.

        // The Timestamp (Bytes 4–7): A 32-bit millisecond integer. This lets you
          // calculate scroll velocity (how fast the user is spinning the wheel)
          // by measuring the time elapsed between packets."

        button = responseWindowInput[1];
        if (button == 1) {
          // '0' button mouse click.
          // printf("button = %d\n", button);
          //printf("mouseX = %d\n", mouseX);
          //printf("mouseY = %d\n", mouseY);
          // Drawing window from the top left (or right).
          printf("    X1 responseWindowInput[24] = %d\n", responseWindowInput[24]);
          printf("    X2 responseWindowInput[25] = %d\n", responseWindowInput[25]);
          printf("      Y1 responseWindowInput[26] = %d\n", responseWindowInput[26]);
          printf("      Y2 responseWindowInput[27] = %d\n", responseWindowInput[27]);

          // The below 'while' loop calculates the coordinate borders for n buttons.
          // Tested on new char 4 columns of * 5 rows = '20'.
            // [12] and [13] have overflow accounted for x
            // [14] and [15] have overflow accounted for y
              // if '[12] + width' is > 255, add overflow to '[13]'.
          // Method is more complicated but useful if you resize the initial window and button sizes.
            // The variables to resize are in the '67' packet 'while' loop above. Examples:
              //printf("width: 50  buttonBorder[1][16]: %d\n", buttonBorder[1][16]);
              //printf("height: 50  buttonBorder[1][18]: %d\n", buttonBorder[1][18]);

          // 2 binary divisions are 0(nlogn) for worst case which is more than comparions ('>=', '>', etc) 0(logn)
            // Newton-Raphson is another binary division method that seems to work for containerized numbers
            // (i.e. below a small threshold 'n' like 255) but doesn't scale well (i.e. multiplication tables
            // with any of the various search algorithms). Internet implied O(nlogn).
          // The mouse clicks 'responseWindowInput[24]-[27]' are compared with 'buttonBorder[j][12]-[15]' for
          // the low and high x and y boundary coordinates to return 8 checks. If all the checks are '1' the button
          // number within the x and y boundaries are returned. Another method uses bit shifting to convert which
          // simplifies the comparison step.
            // Extract mouse X and Y coordinates (Bytes 24-27) with bit shifting.
            //mouseX = responseWindowInput[24] | (responseWindowInput[25] << 8);
            //mouseY = responseWindowInput[26] | (responseWindowInput[27] << 8);
          // A more detailed explanation exists for the first 'if' statement.
            // hypothetical not tested until the window and button xy coordinates are expanded to the screen widths

          // The calculator template text:
          // a  a  a  /
          // 7  8  9  X
          // 4  5  6  -
          // 1  2  3  +
          // (  )  0  =

          // 'j' starts at '1' and is the same as the first packet loop used in the 'write()' step.
          // Buttons are ordered left to right 1-20 or 1-40 and 'j' is used to write the 'charKeyInput[intKeyInputIterator]' after
          // the correct button has been determined in the first 'while' loop.
          j = 1;
          k = 0;
          // The check values for the first button.
          x1LowCheck = 0;
          y1LowCheck = 0;
          x1HighCheck = 0;
          y1HighCheck = 0;
          x2LowCheck = 0;
          y2LowCheck = 0;
          x2HighCheck = 0;
          y2HighCheck = 0;
          while (j < numberButtons) {
            // The check values are reset to '0' each iteration.
            x1LowCheck = 0;
            y1LowCheck = 0;
            x1HighCheck = 0;
            y1HighCheck = 0;
            x2LowCheck = 0;
            y2LowCheck = 0;
            x2HighCheck = 0;
            y2HighCheck = 0;
            // 'k' is used in the high limit for x and y coordinates i.e. 'buttonBorderXXYY[k]', 'buttonBorderXXYY[k+1]', etc.
            k = (j - 1) * 4;
            //printf("j: %d  k: %d\n", j,k);
            //
            // char limits int to 255 and this method overflows into two char elements which uses multiplication to achieve
            // larger numbers (i.e. the mouse click input responseWindowInput[24] and [25]). To find the bottom border for the
            // button, the larger input '[25]' is compared using greater than or equal '>=' to the previously calculated array
            // 'buttonBorder[j][13]' that contains the larger bottom 'x' coordinate border. The larger number is the second
            // element in the two char array elements used to represent larger int numbers and are refered to as 'x2' or 'y2' in
            // contrast with the first element 'x1' or 'y1'. The equation is ((x1 * 256^0) + (x2 * 256^1)...etc). If the 'x2' input
            // (responseWindowInput[25]) is '>=' to the comparison (buttonBorder[j][13]), 'x2LowCheck' passes and proceeds to the
            // next check for 'x1LowCheck'.
            //
            // The 'x1' 'x2' 'low' and 'high' values are difficult to visualize and a diagram is included:
            //
            //          y1y2 low
            //          ________
            //     x1  |        |  x1
            //     x2  |        |  x2
            //    low  |        |  high
            //         |________|
            //          y1y2 high
            //
            // Summary: -'x1x2 low' represents one number.
            //
            //      x1   = 55    =   ( 55  X  256^0 )       x1 = 55
            //      x2   = 0     =   ( 0   X  256^1 )       x2 =  0
            //                                               x =  55    ( 55 + 0 )
            //
            //      y1   = 100   =   ( 100 X  256^0 )       y1 =   100
            //      y2   = 1     =   ( 1   X  256^1 )       y2 =   256
            //                                               y =   356   ( 100 + 256 )
            //
            //          - The standard graph (not flipped) with a point.
            //
            //  400   _|
            //  300   _|     * (x,y)
            //  200   _|
            //  100   _|
            //    0   _|___________
            //         |    |    |
            //        0    50   100
            //
            //          - Coordinates are an upside down graph for y and usual left to right x direction.
            //
            //        0    50   100
            //    0   _|____|____|__
            //  100   _|
            //  200   _|
            //  300   _|
            //  400   _|     * (x,y)
            //
            //         - The coordinates represent a polyline boundary.
            //
            //        0    50   100
            //    0   _|____|____|__
            //  100   _|     |
            //  200   _|     | x = 55
            //  300   _|     |
            //  400   _| ----|-------
            //             y = 356
            //
            //printf("x1 buttonBorder[j][12]:  %d  x2 buttonBorder[j][13]:  %d\n", buttonBorder[j][12], buttonBorder[j][13]);
            //printf("y1 buttonBorder[j][14]:  %d  y2 buttonBorder[j][15]:  %d\n", buttonBorder[j][14], buttonBorder[j][15]);
            //printf("high x1 buttonBorderXXYY[k]:  %d  x2 buttonBorderXXYY[k+1]:  %d\n", buttonBorderXXYY[k], buttonBorderXXYY[k+1]);
            //printf("high y1 buttonBorderXXYY[k+2]:  %d  y2 buttonBorderXXYY[k+3]:  %d\n", buttonBorderXXYY[k+2], buttonBorderXXYY[k+3]);




            //printf("screenCheckOne: %d\n", screenCheckOne);
            //printf("screenCheckZero: %d\n", screenCheckZero);
            // Use the other two 'char[]' 'buttonBorderOne' and 'buttonBorderXXYYOne' since you cant resize regular arrays without using heap memory.
            if (screenCheckOne == 1) {
              // x2 low boundary
              if (responseWindowInput[25] >= buttonBorderOne[j][13]) {
                x2LowCheck = 1;
                // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
                // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
                // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
                // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
                // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
                if (responseWindowInput[25] == buttonBorderOne[j][13] && responseWindowInput[24] >= buttonBorderOne[j][12]) {
                  x1LowCheck = 1;
                }
                else if (responseWindowInput[25] > buttonBorderOne[j][13]) {
                  x1LowCheck = 1;
                }
              }
              // 'y2' low is identical to the above explanation.
              if (responseWindowInput[27] >= buttonBorderOne[j][15]) {
                y2LowCheck = 1;
                if (responseWindowInput[27] == buttonBorderOne[j][15] && responseWindowInput[26] >= buttonBorderOne[j][14]) {
                  y1LowCheck = 1;
                }
                else if (responseWindowInput[27] > buttonBorderOne[j][15]) {
                  y1LowCheck = 1;
                }
              }
              // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
              // x2 high
              if (responseWindowInput[25] <= buttonBorderXXYYOne[k+1]) {
                x2HighCheck = 1;
                if (responseWindowInput[25] == buttonBorderXXYYOne[k+1] && responseWindowInput[24] <= buttonBorderXXYYOne[k]) {
                  x1HighCheck = 1;
                }
                else if (responseWindowInput[25] < buttonBorderXXYYOne[k+1]) {
                  x1HighCheck = 1;
                }
              }
              //
              // x low  = 55
              // x high = 105
              // y low  = 356
              // y high = 506
              //     +  = button clickable area
              //
              //        0    50   100   ...n
              //    0   _|_____|_____|_______
              //  100   _|      |    |
              //  200   _| xlow |    | x high
              //  300   _|      |    |
              //  400   _| -----|----|----
              //         |      |++++| y low
              //         |      |++++|
              //  ...n   | -----|----|----
              //                 y high
              //
              // Clicking the button returns '0-9' or the other calculator inputs.
              //
              // y2 high
              if (responseWindowInput[27] <= buttonBorderXXYYOne[k+3]) {
                y2HighCheck = 1;
                if (responseWindowInput[27] == buttonBorderXXYYOne[k+3] && responseWindowInput[26] <= buttonBorderXXYYOne[k+2]) {
                  y1HighCheck = 1;
                }
                else if (responseWindowInput[27] < buttonBorderXXYYOne[k+3]) {
                  y1HighCheck = 1;
                }
              }
            }
            // Use the other two 'char[]' 'buttonBorder' and 'buttonBorderXXYY'.
            else if (screenCheckZero == 1) {
              // x2 low boundary
              if (responseWindowInput[25] >= buttonBorder[j][13]) {
                x2LowCheck = 1;
                // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
                // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
                // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
                // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
                // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
                if (responseWindowInput[25] == buttonBorder[j][13] && responseWindowInput[24] >= buttonBorder[j][12]) {
                  x1LowCheck = 1;
                }
                else if (responseWindowInput[25] > buttonBorder[j][13]) {
                  x1LowCheck = 1;
                }
              }
              // 'y2' low is identical to the above explanation.
              if (responseWindowInput[27] >= buttonBorder[j][15]) {
                y2LowCheck = 1;
                if (responseWindowInput[27] == buttonBorder[j][15] && responseWindowInput[26] >= buttonBorder[j][14]) {
                  y1LowCheck = 1;
                }
                else if (responseWindowInput[27] > buttonBorder[j][15]) {
                  y1LowCheck = 1;
                }
              }
              // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
              // x2 high
              if (responseWindowInput[25] <= buttonBorderXXYY[k+1]) {
                x2HighCheck = 1;
                if (responseWindowInput[25] == buttonBorderXXYY[k+1] && responseWindowInput[24] <= buttonBorderXXYY[k]) {
                  x1HighCheck = 1;
                }
                else if (responseWindowInput[25] < buttonBorderXXYY[k+1]) {
                  x1HighCheck = 1;
                }
              }
              //
              // x low  = 55
              // x high = 105
              // y low  = 356
              // y high = 506
              //     +  = button clickable area
              //
              //        0    50   100   ...n
              //    0   _|_____|_____|_______
              //  100   _|      |    |
              //  200   _| xlow |    | x high
              //  300   _|      |    |
              //  400   _| -----|----|----
              //         |      |++++| y low
              //         |      |++++|
              //  ...n   | -----|----|----
              //                 y high
              //
              // Clicking the button returns '0-9' or the other calculator inputs.
              //
              // y2 high
              if (responseWindowInput[27] <= buttonBorderXXYY[k+3]) {
                y2HighCheck = 1;
                if (responseWindowInput[27] == buttonBorderXXYY[k+3] && responseWindowInput[26] <= buttonBorderXXYY[k+2]) {
                  y1HighCheck = 1;
                }
                else if (responseWindowInput[27] < buttonBorderXXYY[k+3]) {
                  y1HighCheck = 1;
                }
              }
            }
            //printf("x2LowCheck = %d  y2LowCheck = %d  x2HighCheck = %d  y2HighCheck = %d  ", x2LowCheck, y2LowCheck, x2HighCheck, y2HighCheck);
            //printf("x1LowCheck = %d  y1LowCheck = %d  x1HighCheck = %d  y1HighCheck = %d\n", x1LowCheck, y1LowCheck, x1HighCheck, y1HighCheck);
            // If all the checks are true, the appropriate button is used for input.
            if (x2LowCheck == 1) {
              if (y2LowCheck == 1) {
                if (x2HighCheck == 1) {
                  if (y2HighCheck == 1) {
                    if (x1LowCheck == 1) {
                      if (y1LowCheck == 1) {
                        if (x1HighCheck == 1) {
                          if (y1HighCheck == 1) {
                            // 'j' is the order of the buttons from left to right.
                            //printf("button '  %d  '\n", j);
                            break;
                          }
                        }
                      }
                    }
                  }
                }
              }
            }
            j++;
          }        // 'while'    end bracket for the XY coordinate check

          // 'j' is not a button.
          if (x2LowCheck == 0) {
            j = 0;
          }
          if (y2LowCheck == 0) {
            j = 0;
          }
          if (x2HighCheck == 0) {
            j = 0;
          }
          if (y2HighCheck == 0) {
            j = 0;
          }
          if (x1LowCheck == 0) {
            j = 0;
          }
          if (y1LowCheck == 0) {
            j = 0;
          }
          if (x1HighCheck == 0) {
            j = 0;
          }
          if (y1HighCheck == 0) {
            j = 0;
          }

          // Remove these buttons when the historyWindow is out.
          if (historyCheck == 0) {
            if (j == 5 || j == 6 || j == 7) { // 8, 9, 10
              j = 0;
            }
            else if (j == 9 || j == 10 || j == 11) { // 4, 5, 6
              j = 0;
            }
            else if (j == 13 || j == 14 || j == 15) { // 1, 2, 3
              j = 0;
            }
          }

          // Check for history/keyboard button
          if (j == 0) {
            x1LowCheck = 0;
            y1LowCheck = 0;
            x1HighCheck = 0;
            y1HighCheck = 0;
            x2LowCheck = 0;
            y2LowCheck = 0;
            x2HighCheck = 0;
            y2HighCheck = 0;

            //printf("x %d %d y %d %d width %d %d height %d %d\n", historyButtonPolyfill[12], historyButtonPolyfill[13], historyButtonPolyfill[14], historyButtonPolyfill[15], historyButtonPolyfill[16], historyButtonPolyfill[17], historyButtonPolyfill[18], historyButtonPolyfill[19]);
            // x2 low boundary
            if (responseWindowInput[25] >= historyButtonPolyfill[13]) {
              x2LowCheck = 1;
              // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
              // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
              // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
              // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
              // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
              if (responseWindowInput[25] == historyButtonPolyfill[13] && responseWindowInput[24] >= historyButtonPolyfill[12]) {
                x1LowCheck = 1;
              }
              else if (responseWindowInput[25] > historyButtonPolyfill[13]) {
                x1LowCheck = 1;
              }
            }
            // 'y2' low is identical to the above explanation.
            if (responseWindowInput[27] >= historyButtonPolyfill[15]) {
              y2LowCheck = 1;
              if (responseWindowInput[27] == historyButtonPolyfill[15] && responseWindowInput[26] >= historyButtonPolyfill[14]) {
                y1LowCheck = 1;
              }
              else if (responseWindowInput[27] > historyButtonPolyfill[15]) {
                y1LowCheck = 1;
              }
            }


            // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
            // x2 high
            if (responseWindowInput[25] <= (historyButtonPolyfill[13] + historyButtonPolyfill[17]) ) {
              x2HighCheck = 1;
              if (responseWindowInput[25] == (historyButtonPolyfill[13] +historyButtonPolyfill[17]) && responseWindowInput[24] <= (historyButtonPolyfill[12] + historyButtonPolyfill[16]) ) {
                x1HighCheck = 1;
              }
              else if (responseWindowInput[25] < (historyButtonPolyfill[13] + historyButtonPolyfill[17]) ) {
                x1HighCheck = 1;
              }
            }
            // y2 high
            if (responseWindowInput[27] <= (historyButtonPolyfill[15] + historyButtonPolyfill[19]) ) {
              y2HighCheck = 1;
              if (responseWindowInput[27] == (historyButtonPolyfill[15] + historyButtonPolyfill[19]) && responseWindowInput[26] <= (historyButtonPolyfill[14] + historyButtonPolyfill[18]) ) {
                y1HighCheck = 1;
              }
              else if (responseWindowInput[27] < (historyButtonPolyfill[15] + historyButtonPolyfill[19]) ) {
                y1HighCheck = 1;
              }
            }

            // If all the checks are true, the appropriate button is used for input.
            if (x2LowCheck == 1) {
              if (y2LowCheck == 1) {
                if (x2HighCheck == 1) {
                  if (y2HighCheck == 1) {
                    if (x1LowCheck == 1) {
                      if (y1LowCheck == 1) {
                        if (x1HighCheck == 1) {
                          if (y1HighCheck == 1) {
                            // 'j' is the history/keyboard button.
                            j = 42;
                            //printf("button '  %d  '\n", j);
                          }
                        }
                      }
                    }
                  }
                }
              }
            }

            // 'j' is not a button.
            if (x2LowCheck == 0) {
              j = 0;
            }
            if (y2LowCheck == 0) {
              j = 0;
            }
            if (x2HighCheck == 0) {
              j = 0;
            }
            if (y2HighCheck == 0) {
              j = 0;
            }
            if (x1LowCheck == 0) {
              j = 0;
            }
            if (y1LowCheck == 0) {
              j = 0;
            }
            if (x1HighCheck == 0) {
              j = 0;
            }
            if (y1HighCheck == 0) {
              j = 0;
            }
          } // Closes 'if j == 0' check for 'j == 42' history button.

          // Button coordinates to 'write()' the user's clicked expression from the 'historyWindow'.
          // 'eventCode == 4'
          if (j == 0 && historyCheck == 0) {
            // If the number of inputs do not fit on the screen, 'scrollM' is incremented and
            // used to calculate the start button 'j' and end button 'amountHistoryButtons'.
            amountHistoryButtons = totalCalculations + 1;
            // Holds the square coordinates.
            char historyNumberButtons[amountHistoryButtons][8];
            historyJ = 0;
            // Starting button 'j' used with 'amountHistoryButtons'.
            j = 1 + scrollM;
          // The check values for the first button.
            x1LowCheck = 0;
            y1LowCheck = 0;
            x1HighCheck = 0;
            y1HighCheck = 0;
            x2LowCheck = 0;
            y2LowCheck = 0;
            x2HighCheck = 0;
            y2HighCheck = 0;

//printf("start j %d amountHistoryButton %d\n", j, amountHistoryButtons);

            while (j < amountHistoryButtons) {
              // The check values are reset to '0' each iteration.
              x1LowCheck = 0;
              y1LowCheck = 0;
              x1HighCheck = 0;
              y1HighCheck = 0;
              x2LowCheck = 0;
              y2LowCheck = 0;
              x2HighCheck = 0;
              y2HighCheck = 0;

//

              // Left x coordinate and width is not uniform and only the last
              //                  previous (from array 0 -...n) x coordinate is retained.
              // Current expression starts as the first visible expression.
              historyM = j - 1;
              //historyM = j;
              //printf("j %d  scrollM  %d  historyM %d    amount %d\n", j, scrollM, historyM, amountHistoryButtons);
              k = (10 * keyInputAnswerLength[historyM]) + 20;
              //printf("historyM %d  scrollM %d    k %d len %d\n", historyM, scrollM, k, keyInputAnswerLength[historyM]);
              // 'historyM' is ordered '0-n' height of the window.
              // Determines 'y1y2Low' and 'y1y2High'.
            // todo overflow
              if ((historyWindow[14] + 5 + ((j - scrollM) * 20) ) > 255) {
                historyNumberButtons[historyJ][3] = ( historyWindow[14] + 5 + ((j - scrollM) * 20) ) - 255;
                historyNumberButtons[historyJ][7] = historyWindow[15] + 1;
              }
              else {
                historyNumberButtons[historyJ][3] = historyWindow[14] + 5 + (j - scrollM) * 20;
                historyNumberButtons[historyJ][7] = historyWindow[15];
              }
              if ((historyWindow[14] - 10 + ((j - scrollM) * 20) ) > 255) {
                historyNumberButtons[historyJ][1] = (historyWindow[14] - 10 + ((j - scrollM) * 20) ) - 255;
                historyNumberButtons[historyJ][5] = historyWindow[15] + 1;
              }
              else {
                historyNumberButtons[historyJ][1] = historyWindow[14] - 10 + ((j - scrollM) * 20);
                historyNumberButtons[historyJ][5] = historyWindow[15];
              }

              // 'historyNumberButtons' holds the coordinates in the same order as the 'x1LowCheck, y1LowCheck, ...n'
              // x coordinate plus 'historyWindow' width minus the current expression's length * 10, plus '10' for right edge spacing.
            // todo copy overflow
              historyNumberButtons[historyJ][0] = (historyWindow[12] + historyWindow[16]) - k;  // x1Low
              historyNumberButtons[historyJ][2] = (historyWindow[12] + historyWindow[16]) - 15; // x1High
              historyNumberButtons[historyJ][4] = historyWindow[13] + historyWindow[17];      // x2Low
              historyNumberButtons[historyJ][6] = historyWindow[13] + historyWindow[17];      // x2High
              //printf("  x low     %d %d\n", historyNumberButtons[historyJ][0], historyNumberButtons[historyJ][4]);
              //printf("    x high    %d %d\n", historyNumberButtons[historyJ][2], historyNumberButtons[historyJ][6]);
              //printf("historyJ %d\n", historyJ);
              //printf("  y low     %d %d\n", historyNumberButtons[historyJ][1], historyNumberButtons[historyJ][5]);
              //printf("    y high    %d %d\n", historyNumberButtons[historyJ][3], historyNumberButtons[historyJ][7]);

              // x2 low boundary
              if (responseWindowInput[25] >= historyNumberButtons[historyJ][4]) {
                x2LowCheck = 1;
                if (responseWindowInput[25] == historyNumberButtons[historyJ][4] && responseWindowInput[24] >= historyNumberButtons[historyJ][0]) {
                  x1LowCheck = 1;
                }
                else if (responseWindowInput[25] > historyNumberButtons[historyJ][4]) {
                  x1LowCheck = 1;
                }
              }
              // 'y2' low is identical to the above explanation.
              if (responseWindowInput[27] >= historyNumberButtons[historyJ][5]) {
                y2LowCheck = 1;
                if (responseWindowInput[27] == historyNumberButtons[historyJ][5] && responseWindowInput[26] >= historyNumberButtons[historyJ][1]) {
                  y1LowCheck = 1;
                }
                else if (responseWindowInput[27] > historyNumberButtons[historyJ][5]) {
                  y1LowCheck = 1;
                }
              }
              // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
              // x2 high
              if (responseWindowInput[25] <= historyNumberButtons[historyJ][6]) {
                x2HighCheck = 1;
                if (responseWindowInput[25] == historyNumberButtons[historyJ][6] && responseWindowInput[24] <= historyNumberButtons[historyJ][2]) {
                  x1HighCheck = 1;
                }
                else if (responseWindowInput[25] < historyNumberButtons[historyJ][6]) {
                  x1HighCheck = 1;
                }
              }
              // y2 high
              if (responseWindowInput[27] <= historyNumberButtons[historyJ][7]) {
                y2HighCheck = 1;
                if (responseWindowInput[27] == historyNumberButtons[historyJ][7] && responseWindowInput[26] <= historyNumberButtons[historyJ][3]) {
                  y1HighCheck = 1;
                }
                else if (responseWindowInput[27] < historyNumberButtons[historyJ][7]) {
                  y1HighCheck = 1;
                }
              }
              //printf("x2LowCheck = %d  y2LowCheck = %d  x2HighCheck = %d  y2HighCheck = %d  ", x2LowCheck, y2LowCheck, x2HighCheck, y2HighCheck);
              //printf("x1LowCheck = %d  y1LowCheck = %d  x1HighCheck = %d  y1HighCheck = %d\n", x1LowCheck, y1LowCheck, x1HighCheck, y1HighCheck);
              // If all the checks are true, the appropriate button is used for input.

              if (x2LowCheck == 1) {
                if (y2LowCheck == 1) {
                  if (x2HighCheck == 1) {
                    if (y2HighCheck == 1) {
                      if (x1LowCheck == 1) {
                        if (y1LowCheck == 1) {
                          if (x1HighCheck == 1) {
                            if (y1HighCheck == 1) {
                              // 'historyJ' is the order of the buttons from left to right.
                              // 'write()' updated text input window.
                                                                     //j = 45;
                              //historyJ = j;
                              //printf("historyJ check\n");
                              break;
                            }
                          }
                        }
                      }
                    }
                  }
                }
              }
              historyJ++;
              j++;
            }        // 'while'    end bracket for the XY coordinate check

            //printf("end    j %d < amt %d    expression %d\n", j, amountHistoryButtons, m);

            // 'historyJ' is not a button.
            if (x2LowCheck == 0) {
              historyJ = 0;
            }
            if (y2LowCheck == 0) {
              historyJ = 0;
            }
            if (x2HighCheck == 0) {
              historyJ = 0;
            }
            if (y2HighCheck == 0) {
              historyJ = 0;
            }
            if (x1LowCheck == 0) {
              historyJ = 0;
            }
            if (y1LowCheck == 0) {
              historyJ = 0;
            }
            if (x1HighCheck == 0) {
              historyJ = 0;
            }
            if (y1HighCheck == 0) {
              historyJ = 0;
            }


            // 'j' is not a button.
            if (x2LowCheck == 0) {
              j = 0;
            }
            if (y2LowCheck == 0) {
              j = 0;
            }
            if (x2HighCheck == 0) {
              j = 0;
            }
            if (y2HighCheck == 0) {
              j = 0;
            }
            if (x1LowCheck == 0) {
              j = 0;
            }
            if (y1LowCheck == 0) {
              j = 0;
            }
            if (x1HighCheck == 0) {
              j = 0;
            }
            if (y1HighCheck == 0) {
              j = 0;
            }

            // y1 low and y2 low return 0
            //printf("  %d %d %d %d\n", x2LowCheck, y2LowCheck, x2HighCheck, y2HighCheck);
            //printf("    %d %d %d %d\n", x1LowCheck, y1LowCheck, x1HighCheck, y1HighCheck);
            // 'j' is button 1-8 i.e. click buton, returns 3rd from top
            // 'historyJ' counts j-1 for coordinate boundaries [historyJ][8]
            // 'historyM' determines x coordinate width fom the length char[]
            // 'scrollM' is 0 or more when the calculations exceed the window, i.e. 2+.
            //printf("j %d  historyJ %d  historyM %d    scrollM %d\n", j, historyJ, historyM, scrollM);
            historyJ = j;

            if (historyJ != amountHistoryButtons && historyJ != 0) {
              // loop to 'write()' expression in the 'charKeyInputAnswer[]'
              // todo 'write()' textInput window
              i = 0;
              // 'historyM' is the expression clicked in the 'historyWindow'
              // Find the cumulative length before expression 'historyM' for charKeyInputAnswer['historyM length'].
              // keyInputAnswerLength[2] = '1+3=4' is characters '15 - 21'
              //                         First character      j = 15
              //                         Last  character      k = 21
              //printf("historyM %d\n", historyM);
              //printf("historyJ %d  historyM %d    scrollM %d\n", historyJ, historyM, scrollM);
              historyJ = 0;
              // 'historyJ' is the starting length (instead of 'j').
              while (i < charKeyInputAnswerLength) {
                if (i == j-1) {
                  break;
                }
                //printf("  j %d  i %d historyM %d\n", j, i, historyM);
                historyJ = historyJ + keyInputAnswerLength[i];
                i++;
              }
              // 'k' last character.
              k = historyJ + keyInputAnswerLength[historyM];
              // Return the clicked expression from 'charKeyInputAnswer' (i.e. 15-21).
              // 'write()' in the text input window.
              // XY coordinates.
              clearArea[8] = textBorder[12];
              clearArea[9] = textBorder[13];
              clearArea[10] = textBorder[14];
              clearArea[11] = textBorder[15];
              // Width and height.
              clearArea[12] = textBorder[16];
              clearArea[13] = textBorder[17];
              clearArea[14] = textBorder[18];
              clearArea[15] = textBorder[19];
              clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

              textPolyfill[12] = intButtonX;
              textPolyfill[13] = 0;
              textPolyfill[14] = 10;
              textPolyfill[15] = 0;
              // Width
              textPolyfill[16] = textButtonLowWidth;
              textPolyfill[17] = textButtonHighWidth;
              // Height
              textPolyfill[18] = 60;
              textPolyfill[19] = 0;
              textBorder[12] = intButtonX;
              textBorder[13] = 0;
              // y - The 20 buttons row uses 'intButtonY' = 100
              textBorder[14] = 10; //50
              textBorder[15] = 0;
              //textBorder[16] = windowLowWidth - 50 - 50; //windowLowWidth - intButtonX - intButtonWidth
              textBorder[16] = textButtonLowWidth;
              textBorder[17] = textButtonHighWidth;
              // Button low height. The padding to the first row of 20 input buttons.
              textBorder[18] = 60;
              textBorder[19] = 0;
              // Might not need these in the 'eventCode == 12' or 'eventCode == 22'.
              textPolyfillWrite = write(sock, textPolyfill, sizeof(textPolyfill));
              // 'write()' the 'textBorder' since it's blocked by the textBorder polyfill.
              textBorderWrite = write(sock, textBorder, sizeof(textBorder));

              // 'write()' the entire expression above the answer.
              i = 10;
              n = (i * (keyInputAnswerLength[historyM]));
              // Move the expression, '=', and 'answer' above the 'answer'.
              // Overflow for the y coordinate
              if ((textBorder[14] + 22.5) > 255) {
                keyInputText[14] = (textBorder[14] + 25) - 255;
                keyInputText[15] = textBorder[15] + 1 ;
              }
              else {
                keyInputText[14] = textBorder[14] + 25;
                keyInputText[15] = textBorder[15];
              }
              // Sets 'charKeyInput[]' after the 'eventCode' with the current input in the '= or !=' conditional.
              charKeyInputM = 0;
              intKeyInputIterator = keyInputAnswerLength[historyM];
              // 40 keyInput = 61;
              keyInputAnswer.one = keyInputAnswerLength[historyM];
              keyInputAnswer.string = malloc((keyInputAnswer.one) * sizeof(char));
              while (historyJ < k) {
                //printf("no overflow: %d\n", (textBorder[12] - 5 + textBorder[16] - k) + i);
                // '-15' is an arbitrary number to make the text fit in the box.
                if ( ((textBorder[12] - 15 + textBorder[16] - n) + i ) > 255) {
                  // (low X coordinate - 15 (padding) + low width + 'i' for space) - 255
                  keyInputText[12] = ( (textBorder[12] - 15 + textBorder[16] - n) + i) - 255;
                  // (high X coordiante + high width) + 1
                  keyInputText[13] = textBorder[13] + textBorder[17] + 1;
                }
                else {
                  // low X coordinate - 15 (padding) + low width + 'j' for space
                  keyInputText[12] = (textBorder[12] - 15 + textBorder[16] - n) + i;
                  // high X coordiante + high width
                  keyInputText[13] = textBorder[13] + textBorder[17];
                }
                // '-15' is an arbitrary number to make the text fit in the box.
                previousKeyInput12 = (textBorder[12] - 15 + textBorder[16] - n) + i;
                previousKeyInput13 = textBorder[13] + textBorder[17];
                // Overflow for the decreasing x coordinate.
                if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
                  keyInputText[12] = previousKeyInput12 - 255;
                  keyInputText[13] = previousKeyInput13 + 1;
                }
                else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
                  keyInputText[12] = previousKeyInput12;
                  keyInputText[13] = previousKeyInput13;
                }
                else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
                  keyInputText[12] = previousKeyInput12 + 255;
                  keyInputText[13] = previousKeyInput13 - 1;
                }
                else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
                  keyInputText[12] = previousKeyInput12 + 510;
                  keyInputText[13] = previousKeyInput13 - 2;
                }
                else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
                  keyInputText[12] = previousKeyInput12 + 765;
                  keyInputText[13] = previousKeyInput13 - 3;
                }
                else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
                  keyInputText[12] = previousKeyInput12 + 1020;
                  keyInputText[13] = previousKeyInput13 - 4;
                }
                else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
                  keyInputText[12] = previousKeyInput12 + 1275;
                  keyInputText[13] = previousKeyInput13 - 5;
                }
                else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
                  keyInputText[12] = previousKeyInput12 + 1530;
                  keyInputText[13] = previousKeyInput13 - 6;
                }
                else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
                  keyInputText[12] = previousKeyInput12 + 1785;
                  keyInputText[13] = previousKeyInput13 - 7;
                }
                else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
                  keyInputText[12] = previousKeyInput12 + 2040;
                  keyInputText[13] = previousKeyInput13 - 8;
                }
                else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
                  keyInputText[12] = previousKeyInput12 + 2295;
                  keyInputText[13] = previousKeyInput13 - 9;
                }
                // 'write()' if the text coordinate is greater than the left most text window boundary.
                // Left most text window boundary.
                if ((keyInputText[13] > textBorder[13]) || (keyInputText[13] == textBorder[13] && keyInputText[12] >= textBorder[12]) ) {
                  //printf("  keyInputText[12] %d  keyInputText[13] %d\n", keyInputText[12], keyInputText[13]);
                  // The text string.
                  keyInputText[18] = charKeyInputAnswer[historyJ];
                  //keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
                  //printf("  not write input[%d] %c  x %d %d    y %d %d\n", historyJ, charKeyInputAnswer[historyJ], keyInputText[12], keyInputText[13], keyInputText[14], keyInputText[15]);
                  // Used later to 'write()' the clicked expression in the '= or !=' conditional.
                  keyInputAnswer.string[charKeyInputM] = charKeyInputAnswer[historyJ];
                  //printf(" ...  keyInputAnswer.string[%d]  %c\n", charKeyInputM, keyInputAnswer.string[charKeyInputM]);
                }
                else {
                  //printf("  charSkip\n");
                  // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
                  //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
                //charSkip = 0;
                }
                charKeyInputM++;
                historyJ++;
                // Space incrementer.
                i = i + 10;
                // Starting character for the answer 'm'.
                if (charKeyInputAnswer[historyJ-1] == '=') {
                  m = historyJ;
                }
              }
              keyInputAnswer.string[charKeyInputM] = '\0';
              // For the text box input window.
              // 'write()' the 'answer' and set 'charKeyInput' as only the 'answer'.
              // Overflow for the y coordinate
              if ((textBorder[14] + 22.5) > 255) {
                keyInputText[14] = (textBorder[14] + 55) - 255;
                keyInputText[15] = textBorder[15] + 1 ;
              }
              else {
                keyInputText[14] = textBorder[14] + 55;
                keyInputText[15] = textBorder[15];
              }
              // Decreasing space between characters.
              i = 10;
              // The offfset times the length of the answer.
              n = (i * (k-m));
              //printf("  answer:  start %d  end %d  length %d\n", m, k, k-m, charKeyInputAnswer[m]);
              // Used in  '= or !=' condtional to 'write()' the answer below the input calculation.
              charKeyInputM = 0;
              answerLength = k-m;
              answer = malloc((answerLength) * sizeof(char));
              // 'write()' the answer at the same place.
              while (m < k) {
                // '-15' is an arbitrary number to make the text fit in the box.
                previousKeyInput12 = (textBorder[12] - 15 + textBorder[16] - n) + i;
                previousKeyInput13 = textBorder[13] + textBorder[17];

                // Overflow for the decreasing x coordinate.
                if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
                  keyInputText[12] = previousKeyInput12 - 255;
                  keyInputText[13] = previousKeyInput13 + 1;
                }
                else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
                  keyInputText[12] = previousKeyInput12;
                  keyInputText[13] = previousKeyInput13;
                }
                else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
                  keyInputText[12] = previousKeyInput12 + 255;
                  keyInputText[13] = previousKeyInput13 - 1;
                }
                else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
                  keyInputText[12] = previousKeyInput12 + 510;
                  keyInputText[13] = previousKeyInput13 - 2;
                }
                else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
                  keyInputText[12] = previousKeyInput12 + 765;
                  keyInputText[13] = previousKeyInput13 - 3;
                }
                else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
                  keyInputText[12] = previousKeyInput12 + 1020;
                  keyInputText[13] = previousKeyInput13 - 4;
                }
                else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
                  keyInputText[12] = previousKeyInput12 + 1275;
                  keyInputText[13] = previousKeyInput13 - 5;
                }
                else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
                  keyInputText[12] = previousKeyInput12 + 1530;
                  keyInputText[13] = previousKeyInput13 - 6;
                }
                else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
                  keyInputText[12] = previousKeyInput12 + 1785;
                  keyInputText[13] = previousKeyInput13 - 7;
                }
                else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
                  keyInputText[12] = previousKeyInput12 + 2040;
                  keyInputText[13] = previousKeyInput13 - 8;
                }
                else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
                  keyInputText[12] = previousKeyInput12 + 2295;
                  keyInputText[13] = previousKeyInput13 - 9;
                }
                // 'write()' if the text coordinate is greater than the left most text window boundary.
                // Left most text window boundary.
                if ((keyInputText[13] > textBorder[13]) || (keyInputText[13] == textBorder[13] && keyInputText[12] >= textBorder[12]) ) {
                  // 'write()' the answer.
                  keyInputText[18] = charKeyInputAnswer[m];
                  // Used in  '= or !=' condtional to 'write()' the answer below the input calculation.
                  answer[charKeyInputM] = charKeyInputAnswer[m];
                  //printf(" ...  answer[%d]  %c\n", charKeyInputM, answer[charKeyInputM]);
                  //keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
                }
                else {
                  //printf("  charSkip\n");
                  // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
                  //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
                  //charSkip = 0;
                  //printf("  not writtenchar[%d * %d] %c\n", i, charSkip, charKeyInput[i]);
                }
                charKeyInputM++;
                m++;
                // Space incrementer.
                i = i + 10;
              }
              //printf("    answerLength %d  intKeyInputIterator %d  keyInput  %d\n", answerLength, intKeyInputIterator, keyInput);
              answer[charKeyInputM] = '\0';
              if (screenCheckZero == 1) {
                j = 20;
              }
              else if (screenCheckOne == 1) {
                j = 40;
              }
            } // Closes 'if historyJ != amountHistoryButtons' history input button pressed.
          } // Closes 'if j == 0 && historyCheck == 0' to 'write()' the history window text on click.




///////////

          // Clears the contents of 'charKeyInput[]' when 'clearHistoryWindow' button when clicked.
          // 'eventCode == 4'
          if (j == 0 && historyCheck == 0) {
            // Clear history background fill.
          // todo overflow
            //printf("X %d %d wd %d %d\n", historyWindow[12], historyWindow[13], historyWindow[16], historyWindow[17]);
                                    //  historyWindow /2                          scroll background and 1/2 width of the clear button
            clearHistoryPolyfill[12] = ((historyWindow[12] + historyWindow[16]) / 2) - 10 - 15;
            clearHistoryPolyfill[13] = historyWindow[13];
             if ( ((historyWindow[14] + historyWindow[18]) - 20) > 255) {
               clearHistoryPolyfill[14] = ((historyWindow[14] + historyWindow[18]) - 20) - 255;
               clearHistoryPolyfill[15] = historyWindow[15] + 1;
             }
             else {
               clearHistoryPolyfill[14] = (historyWindow[14] + historyWindow[18]) - 20;
               clearHistoryPolyfill[15] = historyWindow[15];
             }
            clearHistoryPolyfill[16] = 50;
            clearHistoryPolyfill[17] = 0;
            clearHistoryPolyfill[18] = 20;
            clearHistoryPolyfill[19] = 0;
            //printf("  x %d %d  wd %d %d\n", clearHistoryPolyfill[12], clearHistoryPolyfill[13], clearHistoryPolyfill[16], clearHistoryPolyfill[17]);
          //  clearHistoryPolyfillWrite = write(sock, clearHistoryPolyfill, sizeof(clearHistoryPolyfill));
            x1LowCheck = 0;
            y1LowCheck = 0;
            x1HighCheck = 0;
            y1HighCheck = 0;
            x2LowCheck = 0;
            y2LowCheck = 0;
            x2HighCheck = 0;
            y2HighCheck = 0;

            //printf("x %d %d y %d %d width %d %d height %d %d\n", historyButtonPolyfill[12], historyButtonPolyfill[13], historyButtonPolyfill[14], historyButtonPolyfill[15], historyButtonPolyfill[16], historyButtonPolyfill[17], historyButtonPolyfill[18], historyButtonPolyfill[19]);
            // x2 low boundary
            if (responseWindowInput[25] >= clearHistoryPolyfill[13]) {
              x2LowCheck = 1;
              // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
              // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
              // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
              // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
              // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
              if (responseWindowInput[25] == clearHistoryPolyfill[13] && responseWindowInput[24] >= clearHistoryPolyfill[12]) {
                x1LowCheck = 1;
              }
              else if (responseWindowInput[25] > clearHistoryPolyfill[13]) {
                x1LowCheck = 1;
              }
            }
            // 'y2' low is identical to the above explanation.
            if (responseWindowInput[27] >= clearHistoryPolyfill[15]) {
              y2LowCheck = 1;
              if (responseWindowInput[27] == clearHistoryPolyfill[15] && responseWindowInput[26] >= clearHistoryPolyfill[14]) {
                y1LowCheck = 1;
              }
              else if (responseWindowInput[27] > clearHistoryPolyfill[15]) {
                y1LowCheck = 1;
              }
            }

            // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
            // x2 high
            if (responseWindowInput[25] <= (clearHistoryPolyfill[13] + clearHistoryPolyfill[17]) ) {
              x2HighCheck = 1;
              if (responseWindowInput[25] == (clearHistoryPolyfill[13] + clearHistoryPolyfill[17]) && responseWindowInput[24] <= (clearHistoryPolyfill[12] + clearHistoryPolyfill[16]) ) {
                x1HighCheck = 1;
              }
              else if (responseWindowInput[25] < (clearHistoryPolyfill[13] + clearHistoryPolyfill[17]) ) {
                x1HighCheck = 1;
              }
            }
            // y2 high
            if (responseWindowInput[27] <= (clearHistoryPolyfill[15] + clearHistoryPolyfill[19]) ) {
              y2HighCheck = 1;
              if (responseWindowInput[27] == (clearHistoryPolyfill[15] + clearHistoryPolyfill[19]) && responseWindowInput[26] <= (clearHistoryPolyfill[14] + clearHistoryPolyfill[18]) ) {
                y1HighCheck = 1;
              }
              else if (responseWindowInput[27] < (clearHistoryPolyfill[15] + clearHistoryPolyfill[19]) ) {
                y1HighCheck = 1;
              }
            }

            // If all the checks are true, the appropriate button is used for input.
            if (x2LowCheck == 1) {
              if (y2LowCheck == 1) {
                if (x2HighCheck == 1) {
                  if (y2HighCheck == 1) {
                    if (x1LowCheck == 1) {
                      if (y1LowCheck == 1) {
                        if (x1HighCheck == 1) {
                          if (y1HighCheck == 1) {
                            // Button check 'j' usually indicates button or keyboard press for
                            // ASCII but this 'j' indicates 'clearHistory'. 'j = 0' in case it's not reset later.
                            // j = 46;
                            //historyJ = 0;
                            //historyM = 0;
                            j = 0;
                            charKeyInput[0] = '0';
                            charKeyInput[1] = '\0';
                            scrollM = 0;
                            totalCalculations = 0;
                            charKeyInputAnswerLength = 0;
                            answerIterator = 0;
                            i = 0;
                            // Calculation step and scroll button uses length to 'write()' to the 'historyWindow', otherwise
                            // it would be more efficient to '\0' out using length but might not be accurate later since the
                            //  char[] size is unknown.
                            while (keyInputAnswerLength[i] != '\0') {
                              keyInputAnswerLength[i] = '\0';
                              //printf("  keyInputAnswerLength[%d] %d\n", i, keyInputAnswerLength[i]);
                              i++;
                            }
                            i = 0;
                            while (charKeyInputAnswer[i] != '\0') {
                              charKeyInputAnswer[i] = '\0';
                              //printf("      charKeyInputAnswer[%d] %d\n", i, charKeyInputAnswer[i]);
                              i++;
                            }
                            //printf("button '  %d  '\n", j);
                          }
                        }
                      }
                    }
                  }
                }
              }
            }

            // 'j' is not a button.
            if (x2LowCheck == 0) {
              j = 0;
            }
            if (y2LowCheck == 0) {
              j = 0;
            }
            if (x2HighCheck == 0) {
              j = 0;
            }
            if (y2HighCheck == 0) {
              j = 0;
            }
            if (x1LowCheck == 0) {
              j = 0;
            }
            if (y1LowCheck == 0) {
              j = 0;
            }
            if (x1HighCheck == 0) {
              j = 0;
            }
            if (y1HighCheck == 0) {
              j = 0;
            }
          } // Closes 'clearHistory' button click.

          ///////////////////////////////////////
          //////////////////////////////////////

          // charKeyInput[intKeyInputIterator];
          // the character array from 'eventCode == 2' for keyboard input where the calculation is completed and written to the text window.
          buttonPressCheck = 1;
          //printf("j:%d\n", j);
          //printf("    j %d  input:%c  charSkip: %d\n", j, keyInput, charSkip);
          //printf("Backspace 'charKeyInput[%d]' %c\n", intKeyInputIterator, keyInput);

          // 'screenCheckZero' 0.) small screen size.
          if (screenCheckZero == 1) {
            // key inputs are: keyInputX11 == 22 || keyInputX11 == 54
            // 'screenSizeZero' and '...One' button clicks for 'j'
            //    'del'                          'c'
            if ( ( j == 2 || j == 17) ) {
              charSkip = 1;
            }
            // If the input text window is full, skip until 'Backspace' or 'c' clear.
            if (charSkip == 0) {
              continue;
            }
            if (j == 0) {
              keyInput = '\0'; // ASCII 0
            }
            // 'Shift' and '9' or '0' = '(' or ')
            else if (j == 1) {
              // Change 'keyInput' between '(' and ')' for the button press.
              if (previousKeyStart == 0) {
                keyInput = 40;
                previousKeyStart = 40;
              }
              else if (previousKeyStart == 40) {
                keyInput = 41;
                previousKeyStart = 1;
              }
              //printf("keyInput %c  previousKeyStart %c\n", keyInput, previousKeyStart);
              //previousKeyInputX11 = 50;
            }
            // 'Backspace' or 'del'
            else if (j == 2) {
              keyInputX11 = 22;
            }
            // 'Shift' and '5' = '%'
            else if (j == 3) {
              keyInput = 37;
              //previousKeyInputX11 = 50;
            }
            // '/'
            else if (j == 4) {
              keyInput = 47;
            }

            // '7'
            else if (j == 5) {
              keyInput = 55;
            }
            // '8'
            else if (j == 6) {
              keyInput = 56;
            }
            // '9'
            else if (j == 7) {
              keyInput = 57;
            }
            // 'Shift' and '8' = '*'
            else if (j == 8) {
              keyInput = 42;
              //previousKeyInputX11 = 50;
            }

            // '4'
            else if (j == 9) {
              keyInput = 52;
            }
            // '5'
            else if (j == 10) {
              keyInput = 53;
            }
            // '6'
            else if (j == 11) {
              keyInput = 54;
            }
            // '-'
            else if (j == 12) {
              keyInput = 45;
            }

            // '1'
            else if (j == 13) {
              keyInput = 49;
            }
            // '2'
            else if (j == 14) {
              keyInput = 50;
            }
            // '3'
            else if (j == 15) {
              keyInput = 51;
            }
            // 'Shift' and '=' '+'
            else if (j == 16) {
              keyInput = 43;
              //previousKeyInputX11 = ;
            }

            // 'c'
            else if (j == 17) {
              keyInput = 99;
              //charKeyInput = malloc(255 * sizeof(char));
              intKeyInputIterator = 0;
            }
            // '0'
            else if (j == 18) {
              keyInput = 48;
            }
            // '.'
            else if (j == 19) {
              keyInput = 46;
            }
            // '='
            else if (j == 20) {
              keyInput = 61;
            }
          }
          // 'screenCheckOne' 1.) larger screen size.
          else if (screenCheckOne == 1) {
            // key inputs are: keyInputX11 == 22 || keyInputX11 == 54
            // 'screenSizeZero' and '...One' button clicks for 'j'
            //    'del'        'c'
            if (j == 6 || j == 37) {
              charSkip = 1;
            }
            // If the input text window is full, skip until 'Backspace' or 'c' clear.
            if (charSkip == 0) {
              continue;
            }
            // '<>'
            if (j == 1) {
              keyInput = 48;
            }
            // 'rad'
            else if (j == 2) {
              keyInput = 48;
            }
            // 'sqrt'
            else if (j == 3) {
              keyInput = 48;
            }
            // '|x|'
            else if (j == 4) {
              keyInput = 48;
            }
            // 'Shift' and '9' or '0' = '(' or ')'
            else if (j == 5) {
              // Change 'keyInput' between '(' and ')' for the button press.
              if (previousKeyStart == 0) {
                keyInput = 40;
                previousKeyStart = 40;
              }
              else if (previousKeyStart == 40) {
                keyInput = 41;
                previousKeyStart = 0;
              }
              //printf("keyInput %c  previousKeyStart %c\n", keyInput, previousKeyStart);
              //previousKeyInputX11 = 50;
            }
            // 'Backspace' or 'del'
            else if (j == 6) {
              keyInputX11 = 22;
            }
            // 'Shift' and '5' = '%'
            else if (j == 7) {
              keyInput = 37;
              //previousKeyInputX11 = 50;
            }
            // '/'
            else if (j == 8) {
              keyInput = 47;
            }

            // 'sin'
            else if (j == 9) {
              keyInput = 48;
            }
            // 'cos'
            else if (j == 10) {
              keyInput = 48;
            }
            // 'tan'
            else if (j == 11) {
              keyInput = 48;
            }
            // 'pi'
            else if (j == 12) {
              keyInput = 48;
            }
            // '7'
            else if (j == 13) {
              keyInput = 55;
            }
            // '8'
            else if (j == 14) {
              keyInput = 56;
            }
            // '9'
            else if (j == 15) {
              keyInput = 57;
            }
            // 'Shift' and '8' '*'
            else if (j == 16) {
              keyInput = 42;
              //previousKeyInputX11 = 50;
            }

            // 'ln'
            else if (j == 17) {
              keyInput = 48;
            }
            // 'log'
            else if (j == 18) {
              keyInput = 48;
            }
            // '1/x'
            else if (j == 19) {
              keyInput = 48;
            }
            // 'e'
            else if (j == 20) {
              keyInput = 48;
            }
            // '4'
            else if (j == 21) {
              keyInput = 52;
            }
            // '5'
            else if (j == 22) {
              keyInput = 53;
            }
            // '6'
            else if (j == 23) {
              keyInput = 54;
            }
            // ''-'
            else if (j == 24) {
              keyInput = 45;
            }

            // 'e^2'
            else if (j == 25) {
              keyInput = 48;
            }
            // 'x^2'
            else if (j == 26) {
              keyInput = 48;
            }
            // 'x^x'
            else if (j == 27) {
              keyInput = 48;
            }
            // 'x^x'
            else if (j == 28) {
              keyInput = 48;
            }
            // '1'
            else if (j == 29) {
              keyInput = 49;
            }
            // '2'
            else if (j == 30) {
              keyInput = 50;
            }
            // '3'
            else if (j == 31) {
              keyInput = 51;
            }
            // 'Shift' and '=' '+'
            else if (j == 32) {
              keyInput = 43;
              //previousKeyInputX11 = ;
            }

            // 'o'
            else if (j == 33) {
              keyInput = 48;
            }
            // 'o'
            else if (j == 34) {
              keyInput = 48;
            }
            // 'o'
            else if (j == 35) {
              keyInput = 48;
            }
            // 'o'
            else if (j == 36) {
              keyInput = 48;
            }
            // 'c'
            else if (j == 37) {
              keyInput = 99;
              //charKeyInput = malloc(255 * sizeof(char));
              intKeyInputIterator = 0;
            }
            // '0'
            else if (j == 38) {
              keyInput = 48;
            }
            // '.'
            else if (j == 39) {
              keyInput = 46;
            }
            // '='
            else if (j == 40) {
              keyInput = 61;
            }
          } // Closes 'screenCheckOne == 1'
       // does not account for screensize

//////////////////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////////////////

          if (j == 42) {
            // 'write()' the button's background.
            //historyButtonPolyfill[8] = gcID.one + gcIDFour;
            //historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
            //borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));
            // Button is pressed to retract the historyWindow.
            if (historyCheck == 0) {
//bookmark - button click 4
              // Redefine the 'clearArea' opcode 61 packet to the current specifications.
              // XY coordinates.
              clearArea[8] = historyButton[12];
              clearArea[9] = historyButton[13];
              clearArea[10] = historyButton[14];
              clearArea[11] = historyButton[15];
              // Width and height.
              clearArea[12] = historyButton[16];
              clearArea[13] = historyButton[17];
              clearArea[14] = historyButton[18];
              clearArea[15] = historyButton[19];
              clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
              //printf("write the history button\n");

              historyButtonPolyfill[8] = gcID.one + gcIDSix;
              historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
              borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));
              historyCheck = 1;

              // Calculates the coordinates for one 45 degree arc and mirrors for the other 7.
              i = 0;      // x
              m = 10;     // radius
              j = m;      // y = R (radius)
              k = 1 - j;  // P = 1 - R
              // The loop draws points 0-j at the same time for each 1/8 of the circle.
              // Offset centers the circle.
              xOffset = 12;
              yOffset = 12;

              while (i <= j) {
                // Visually starts drawing at the bottom of the circle since
                // screen coordinates 'y' are drawn upside down but it's the
                // top of the circle mathematically.
                if (k < 0) {
                  k = k + ((2 * i) + 1);
                }
                else if (k >= 0) {
                  j--;
                  k = k + ((2 * (i - j)) + 1);
                }
                //printf("x %d  y %d  p %d\n", i, j, k);
                //printf("i %d\n", i);
                // They are numbered clockwise.
                // 1) (x, -y)
                polyPoint[12] = (historyButton[12] + xOffset) + i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = historyButton[14] + yOffset - j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // These two arcs are not skipped
                // 2) (y, -x)
                polyPoint[12] = (historyButton[12] + xOffset) + j;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) - i;
                polyPoint[15] = historyButton[15];
                //polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 3) (y, x)
                polyPoint[12] = (historyButton[12] + xOffset) + j;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) + i;
                polyPoint[15] = historyButton[15];
                //polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));

                // 'write()' the arrow using the last coordinate of the third 1/8.
                if (i == j) {
                  // First point.
                  polyLine[12] = polyPoint[12] - 2;
                  polyLine[13] = polyPoint[13];
                  polyLine[14] = polyPoint[14] - 2;
                  polyLine[15] = polyPoint[15];
                  // Second point.
                  polyLine[16] = polyPoint[12] + 1;
                  polyLine[17] = polyPoint[13];
                  polyLine[18] = polyPoint[14] - 5;
                  polyLine[19] = polyPoint[15];
                  // Third point.
                  polyLine[20] = polyPoint[12] + 3;
                  polyLine[21] = polyPoint[13];
                  polyLine[22] = polyPoint[14] - 1;
                  polyLine[23] = polyPoint[15];
                  polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                }

                // 4) (x, y)
                polyPoint[12] = (historyButton[12] + xOffset) + i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) + j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 5) (-x, y)
                polyPoint[12] = (historyButton[12] + xOffset) - i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) + j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 6) (-y, -x)
                polyPoint[12] = (historyButton[12] + xOffset) - j;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) + i;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 7) (-y, -x)
                polyPoint[12] = (historyButton[12] + xOffset) - j;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) - i;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                // 8) (-x, -y)
                polyPoint[12] = (historyButton[12] + xOffset) - i;
                polyPoint[13] = historyButton[13];
                polyPoint[14] = (historyButton[14] + yOffset) - j;
                polyPoint[15] = historyButton[15];
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                i++;
              }
              // gcIDSeven; - smaller font.
              // 'write()' the 'h'.
              historyText[12] = historyButton[12] + 7;                   // X
              historyText[13] = historyButton[13];
              historyText[14] = historyButton[14] + 18;                   // + 22.5; // Y
              historyText[15] = historyButton[15];
              historyText[16] = 1;                                   // length of the string
              historyText[17] = 0;                                   // horizontal shift between characters
              historyText[18] = 'h';                                 // The text strings (STRING8).
              historyText[19] = 0;
              buttonTextWrite = write(sock, historyText, sizeof(historyText));

    /////////////

              // 'historyWindow' slide in animation.
              // x, y
              // y coordinate overflow -  previously + 2
              if ((buttonBorder[4][18] * 3) + 21 < 256 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21;
                historyWindowBorder[19] = 0;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 255 && (buttonBorder[4][18] * 3) + 21 < 511 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 255;
                historyWindowBorder[19] = 1;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 510 && (buttonBorder[4][18] * 3) + 21 < 766 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 510;
                historyWindowBorder[19] = 2;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 765 && (buttonBorder[4][18] * 3) + 21 < 1021 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 765;
                historyWindowBorder[19] = 3;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1020 && (buttonBorder[4][18] * 3) + 21 < 1276 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1020;
                historyWindowBorder[19] = 4;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1275 && (buttonBorder[4][18] * 3) + 21 < 1531 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1275;
                historyWindowBorder[19] = 5;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1530 && (buttonBorder[4][18] * 3) + 21 < 1786 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1530;
                historyWindowBorder[19] = 6;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1785 && (buttonBorder[4][18] * 3) + 21 < 2041 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1785;
                historyWindowBorder[19] = 7;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 2040 && (buttonBorder[4][18] * 3) + 21 < 2296 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 2040;
                historyWindowBorder[19] = 8;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 2295 && (buttonBorder[4][18] * 3) + 21 < 2551 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 2295;
                historyWindowBorder[19] = 9;
              }

              historyWindow[12] = 0;
              historyWindow[13] = 0;
              historyWindow[14] = buttonBorder[8][14];
              historyWindow[15] = buttonBorder[8][15];
              // width, height  + n to cover the borders.
              historyWindow[18] = historyWindowBorder[18];
              historyWindow[19] = historyWindowBorder[19];

              historyWindowBorder[12] = 0;
              historyWindowBorder[13] = 0;
              historyWindowBorder[14] = buttonBorder[8][14];
              historyWindowBorder[15] = buttonBorder[8][15];

              // 'historyWindow' slide in animation.
              // Clear the window while the window retracts.
              clearArea[8] = 0;
              clearArea[9] = 0;
              clearArea[10] = historyWindow[14];
              clearArea[11] = historyWindow[15];
              //
              //
              clearArea[14] = historyWindow[18] + 1;
              clearArea[15] = historyWindow[19];

              i = 0;
              j = (buttonBorder[4][16] * 3) + 21 + 50;
              //while (i < ( (buttonBorder[4][16] * 4) + 20 + 1) ) {      // 5
              // Decreasing the number and modulo division by a decimal place determines speed.
              while (i < 90000) {
                if (i % 100 == 0) {
                  // Clears the entire width of the history window.

                  // y coordinate overflow
                  if (j + 5 < 256 ) {
                    clearArea[12] = j + 5;
                    clearArea[13] = 0;
                  }
                  else if ( j + 5 > 255 && j + 5 < 511 ) {
                    clearArea[12] = j + 5 - 255;
                    clearArea[13] = 1;
                  }
                  else if ( j + 5 > 510 && j + 5 < 766 ) {
                    clearArea[12] = j + 5 - 510;
                    clearArea[13] = 2;
                  }
                  else if ( j + 5 > 765 && j + 5 < 1021 ) {
                    clearArea[12] = j + 5 - 765;
                    clearArea[13] = 3;
                  }
                  else if ( j + 5 > 1020 && j + 5 < 1276 ) {
                    clearArea[12] = j + 5 - 1020;
                    clearArea[13] = 4;
                  }
                  else if ( j + 5 > 1275 && j + 5 < 1531 ) {
                    clearArea[12] = j + 5 - 1275;
                    clearArea[13] = 5;
                  }
                  else if ( j + 5 > 1530 && j + 5 < 1786 ) {
                    clearArea[12] = j + 5 - 1530;
                    clearArea[13] = 6;
                  }
                  else if ( j + 5 > 1785 && j + 5 < 2041 ) {
                    clearArea[12] = j + 5 - 1785;
                    clearArea[13] = 7;
                  }
                  else if ( j + 5 > 2040 && j + 5 < 2296 ) {
                    clearArea[12] = j + 5 - 2040;
                    clearArea[13] = 8;
                  }
                  else if ( j + 5 > 2295 && j + 5 < 2551 ) {
                    clearArea[12] = j + 5 - 2295;
                    clearArea[13] = 9;
                  }
                  clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
                  // y coordinate overflow
                  if (j < 256 ) {
                    historyWindowBorder[16] = j;
                    historyWindowBorder[17] = 0;
                  }
                  else if ( j > 255 && j < 511 ) {
                    historyWindowBorder[16] = j - 255;
                    historyWindowBorder[17] = 1;
                  }
                  else if ( j > 510 && j < 766 ) {
                    historyWindowBorder[16] = j - 510;
                    historyWindowBorder[17] = 2;
                  }
                  else if ( j > 765 && j < 1021 ) {
                    historyWindowBorder[16] = j - 765;
                    historyWindowBorder[17] = 3;
                  }
                  else if ( j > 1020 && j < 1276 ) {
                    historyWindowBorder[16] = j - 1020;
                    historyWindowBorder[17] = 4;
                  }
                  else if ( j > 1275 && j < 1531 ) {
                    historyWindowBorder[16] = j - 1275;
                    historyWindowBorder[17] = 5;
                  }
                  else if ( j > 1530 && j < 1786 ) {
                    historyWindowBorder[16] = j - 1530;
                    historyWindowBorder[17] = 6;
                  }
                  else if ( j > 1785 && j < 2041 ) {
                    historyWindowBorder[16] = j - 1785;
                    historyWindowBorder[17] = 7;
                  }
                  else if ( j > 2040 && j < 2296 ) {
                    historyWindowBorder[16] = j - 2040;
                    historyWindowBorder[17] = 8;
                  }
                  else if ( j > 2295 && j < 2551 ) {
                    historyWindowBorder[16] = j - 2295;
                    historyWindowBorder[17] = 9;
                  }
//                  printf("    i %d   j %d    x %d\n", i, j, ((buttonBorder[4][16] * 3) + 50 + 20 + 2) );
                  historyWindow[16] = historyWindowBorder[16];
                  historyWindow[17] = historyWindowBorder[17];
                  historyWindowWrite = write(sock, historyWindow, sizeof(historyWindow));
                  historyWindowBorderWrite = write(sock, historyWindowBorder, sizeof(historyWindowBorder));

                  // Rewrite the buttons 7, 11, 15, 6, 10, 14, 5, 9, 13
                  // char historyWindowButton[9];
                  // History window x coordinate is less than the 'nth' column x coordinate (left side of button).
                  subsetButtonPolyfill[8] = gcID.one + gcIDFour;
                  m = 0;
                  n = 0;
                  k = 0;
                  // 7, 11, 15
                  if ( historyWindow[16] < (buttonPolyfill[7][12] + buttonPolyfill[7][16]) ) {
                    m = 0;
                    n = 3;
                  }
                  if (historyWindow[16] < (buttonPolyfill[6][12] + buttonPolyfill[7][16])) {
                    m = 3;
                    n = 6;
                  }
                  if (historyWindow[16] < (buttonPolyfill[5][12] + buttonPolyfill[7][16])) {
                    m = 6;
                    n = 9;
                  }

                  while (m < n) {
                    k = historyWindowButton[m];
                    subsetButtonPolyfill[12] = buttonPolyfill[k][12];
                    subsetButtonPolyfill[13] = buttonPolyfill[k][13];
                    subsetButtonPolyfill[14] = buttonPolyfill[k][14];
                    subsetButtonPolyfill[15] = buttonPolyfill[k][15];
                    subsetButtonPolyfill[16] = buttonPolyfill[k][16];
                    subsetButtonPolyfill[17] = buttonPolyfill[k][17];
                    subsetButtonPolyfill[18] = buttonPolyfill[k][18];
                    subsetButtonPolyfill[19] = buttonPolyfill[k][19];

                    subsetButtonBorder[12] = buttonBorder[k][12];
                    subsetButtonBorder[13] = buttonBorder[k][13];
                    subsetButtonBorder[14] = buttonBorder[k][14];
                    subsetButtonBorder[15] = buttonBorder[k][15];
                    subsetButtonBorder[16] = buttonBorder[k][16];
                    subsetButtonBorder[17] = buttonBorder[k][17];
                    subsetButtonBorder[18] = buttonBorder[k][18];
                    subsetButtonBorder[19] = buttonBorder[k][19];

                    subsetButtonText[12] = buttonText[k][12];
                    subsetButtonText[13] = buttonText[k][13];
                    subsetButtonText[14] = buttonText[k][14];
                    subsetButtonText[15] = buttonText[k][15];
                    subsetButtonText[16] = buttonText[k][16];
                    subsetButtonText[17] = buttonText[k][17];
                    subsetButtonText[18] = buttonText[k][18];
                    subsetButtonText[19] = buttonText[k][19];

                    buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
                    borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
                    buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                    m++;
                  }
                  if (j == 0) {
                    break;
                  }
                  j--;
                  //printf("j %d  x %d %d\n", j, historyWindow[16], historyWindow[17]);
                }
                // Delays the graphic by consuming resources. Depends on 'X11' compared with
                // a different resource equation and assumes OS scaling.
                polyPoint[12] = 0;
                polyPoint[13] = 0;
                polyPoint[14] = 0;
                polyPoint[15] = 0;
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                //printf("i %d\n", i);
                i++;
              }

              // Remove overhang - width
              clearArea[12] = 1;
              clearArea[13] = 0;
              clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

////////////

              // Remove the delay graphic polyPoint 'write()'.
              // Might not exist but X11 probably uses memory to count.
              clearArea[8] = 0;
              clearArea[9] = 0;
              clearArea[10] = 0;
              clearArea[11] = 0;
              clearArea[12] = 1;
              clearArea[13] = 0;
              clearArea[14] = 1;
              clearArea[15] = 0;
              clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
            }
//bookmark button click 4 slide out - replaced
            else if (historyCheck == 1) {
              // Clear the previous button symbol.
              // XY coordinates.
              clearArea[8] = historyButton[12];
              clearArea[9] = historyButton[13];
              clearArea[10] = historyButton[14];
              clearArea[11] = historyButton[15];
              // Width and height.
              clearArea[12] = historyButton[16];
              clearArea[13] = historyButton[17];
              clearArea[14] = historyButton[18];
              clearArea[15] = historyButton[19];
              clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

                //historyButtonPolyfill[8] = gcID.one + gcIDSix;
              historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
              borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));
              historyCheck = 0;

              // Calculates the coordinates for one 45 degree arc and mirrors for the other 7.
              i = 0;      // x
              m = 10;     // radius
              j = m;      // y = R (radius)
              k = 1 - j;  // P = 1 - R
              // The loop draws points 0-j at the same time for each 1/8 of the circle.
              // Offset centers the circle.

              xOffset = 12;
              yOffset = 12;

              while (i <= j) {
                // Visually starts drawing at the bottom of the circle since
                // screen coordinates 'y' are drawn upside down but it's the
                // top of the circle mathematically.
                if (k < 0) {
                  k = k + ((2 * i) + 1);
                }
                else if (k >= 0) {
                  j--;
                  k = k + ((2 * (i - j)) + 1);
                }
                //printf("x %d  y %d  p %d\n", i, j, k);
                //printf("i %d\n", i);
                // The 1/8 arcs are numbered clockwise and
                // these arcs are skipped:
                //   2) (y, -x)
                //   3) (y, x)
                //   6) (-y, -x)
                //   7) (-y, -x)

                // 'write()' the horizontal lines using the first
                // point from 1-8 and 4-5. The third point is repeated
                // to reuse 'polyLine' char[] from the history button.
                if (i == 5) {
                  // 1) (x, -y)
                  // First point.
                  polyLine[12] = (historyButton[12] + xOffset) + i;
                  polyLine[13] = historyButton[13];
                  polyLine[14] = (historyButton[14] + yOffset) - j;
                  polyLine[15] = historyButton[15];
                  // 8) (-x, -y)
                  // Second point.
                  polyLine[16] = (historyButton[12] + xOffset) - i;
                  polyLine[17] = historyButton[13];
                  polyLine[18] = (historyButton[14] + yOffset) - j;
                  polyLine[19] = historyButton[15];
                  // Third point.
                  polyLine[20] = polyLine[16];
                  polyLine[21] = polyLine[17];
                  polyLine[22] = polyLine[18];
                  polyLine[23] = polyLine[19];
                  polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                  // 4) (x, y)
                  // First point.
                  polyLine[12] = (historyButton[12] + xOffset) + i;
                  polyLine[13] = historyButton[13];
                  polyLine[14] = (historyButton[14] + yOffset) + j;
                  polyLine[15] = historyButton[15];
                  // 5) (-x, y)
                  // Second point.
                  polyLine[16] = (historyButton[12] + xOffset) - i;
                  polyLine[17] = historyButton[13];
                  polyLine[18] = (historyButton[14] + yOffset) + j;
                  polyLine[19] = historyButton[15];
                  // Third point.
                  polyLine[20] = polyLine[16];
                  polyLine[21] = polyLine[17];
                  polyLine[22] = polyLine[18];
                  polyLine[23] = polyLine[19];
                  polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                }
                // 'write()' the 1/8 corners for 1,4,5,8 and
                // vertical and horizontal lines.
                if (i > 4) {
                  // 1) (x, -y)
                  polyPoint[12] = (historyButton[12] + xOffset) + i;
                  polyPoint[13] = historyButton[13];
                  polyPoint[14] = (historyButton[14] + yOffset) - j;
                  polyPoint[15] = historyButton[15];
                  polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                  // 1 and 4 right vertical line coordinate 'write()'.
                  if (i == j) {
                    // First point.
                    polyLine[12] = polyPoint[12];
                    polyLine[13] = polyPoint[13];
                    polyLine[14] = polyPoint[14];
                    polyLine[15] = polyPoint[15];
                  }
                  // 4) (x, y)
                  polyPoint[12] = (historyButton[12] + xOffset) + i;
                  polyPoint[13] = historyButton[13];
                  polyPoint[14] = (historyButton[14] + yOffset) + j;
                  polyPoint[15] = historyButton[15];
                  polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                  // 1 and 4 right vertical line coordinate 'write()' uses the last coordinate.
                  if (i == j) {
                    // Second point.
                    polyLine[16] = polyPoint[12];
                    polyLine[17] = polyPoint[13];
                    polyLine[18] = polyPoint[14];
                    polyLine[19] = polyPoint[15];
                    // Third point.
                    polyLine[20] = polyPoint[12];
                    polyLine[21] = polyPoint[13];
                    polyLine[22] = polyPoint[14];
                    polyLine[23] = polyPoint[15];
                    polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                  }
                  // 5) (-x, y)
                  polyPoint[12] = (historyButton[12] + xOffset) - i;
                  polyPoint[13] = historyButton[13];
                  polyPoint[14] = (historyButton[14] + yOffset) + j;
                  polyPoint[15] = historyButton[15];
                  polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                  // 5 and 8 left vertical line coordinate 'write()'.
                  if (i == j) {
                    // First point.
                    polyLine[12] = polyPoint[12];
                    polyLine[13] = polyPoint[13];
                    polyLine[14] = polyPoint[14];
                    polyLine[15] = polyPoint[15];
                  }
                  // 8) (-x, -y)
                  polyPoint[12] = (historyButton[12] + xOffset) - i;
                  polyPoint[13] = historyButton[13];
                  polyPoint[14] = (historyButton[14] + yOffset) - j;
                  polyPoint[15] = historyButton[15];
                  polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                  // 5 and 8 left vertical line coordinate 'write()'.
                  if (i == j) {
                    // Second point.
                    polyLine[16] = polyPoint[12];
                    polyLine[17] = polyPoint[13];
                    polyLine[18] = polyPoint[14];
                    polyLine[19] = polyPoint[15];
                    // Third point.
                    polyLine[20] = polyPoint[12];
                    polyLine[21] = polyPoint[13];
                    polyLine[22] = polyPoint[14];
                    polyLine[23] = polyPoint[15];
                    polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                  }
                }
                i++;
              }

              // 'write()' the 'screen' and 'keyboard' for the button.
              // 'screen' first point.
              polyLine[12] = (historyButton[12] + xOffset) - 2;
              polyLine[13] = historyButton[13];
              polyLine[14] = (historyButton[14] + yOffset) - 5;
              polyLine[15] = historyButton[15];
              // 8) (-x, -y)
              // Second point.
              polyLine[16] = (historyButton[12] + xOffset) + 3;
              polyLine[17] = historyButton[13];
              polyLine[18] = (historyButton[14] + yOffset) - 5;
              polyLine[19] = historyButton[15];
              // Third point.
              polyLine[20] = polyLine[16];
              polyLine[21] = polyLine[17];
              polyLine[22] = polyLine[18];
              polyLine[23] = polyLine[19];
              polyLineWrite = write(sock, polyLine, sizeof(polyLine));
              i = 0;
              j = 0;
              while (i < 5) {
                // 'write()' the 'keyboard' for the button.
                //printf("i %d  j %d\n", i, j);
                // First point.
                polyLine[12] = (historyButton[12] + xOffset) + (i-1);
                polyLine[13] = historyButton[13];
                polyLine[14] = (historyButton[14] + yOffset) + (j-1); // -1;
                polyLine[15] = historyButton[15];
                // 8) (-x, -y)
                // Second point.
                polyLine[16] = (historyButton[12] + xOffset) + (i-1);
                polyLine[17] = historyButton[13];
                polyLine[18] = (historyButton[14] + yOffset) + j;
                polyLine[19] = historyButton[15];
                // Third point is repeated.
                polyLine[20] = polyLine[16];
                polyLine[21] = polyLine[17];
                polyLine[22] = polyLine[18];
                polyLine[23] = polyLine[19];
                polyLineWrite = write(sock, polyLine, sizeof(polyLine));
                // 'break' during after the second row 'write()'.
                if (i == 3 && j == 3) {
                  break;
                }
                // Repeats the second row incrementing 'y' coordinate with 'j'.
                if (i == 3) {
                  j = 3;
                  i = 0;
                }
                // Increase 'i' or the 'x' coordiante.
                else {
                  i++;
                  i++;
                  i++;
                }
              }

///////////

              // 'historyWindow' slide out animation.
              // x, y
              // y coordinate overflow -  previously + 2
              if ((buttonBorder[4][18] * 3) + 21 < 256 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21;
                historyWindowBorder[19] = 0;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 255 && (buttonBorder[4][18] * 3) + 21 < 511 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 255;
                historyWindowBorder[19] = 1;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 510 && (buttonBorder[4][18] * 3) + 21 < 766 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 510;
                historyWindowBorder[19] = 2;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 765 && (buttonBorder[4][18] * 3) + 21 < 1021 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 765;
                historyWindowBorder[19] = 3;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1020 && (buttonBorder[4][18] * 3) + 21 < 1276 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1020;
                historyWindowBorder[19] = 4;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1275 && (buttonBorder[4][18] * 3) + 21 < 1531 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1275;
                historyWindowBorder[19] = 5;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1530 && (buttonBorder[4][18] * 3) + 21 < 1786 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1530;
                historyWindowBorder[19] = 6;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 1785 && (buttonBorder[4][18] * 3) + 21 < 2041 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1785;
                historyWindowBorder[19] = 7;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 2040 && (buttonBorder[4][18] * 3) + 21 < 2296 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 2040;
                historyWindowBorder[19] = 8;
              }
              else if ( (buttonBorder[4][18] * 3) + 21 > 2295 && (buttonBorder[4][18] * 3) + 21 < 2551 ) {
                historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 2295;
                historyWindowBorder[19] = 9;
              }

              historyWindow[12] = 0;
              historyWindow[13] = 0;
              historyWindow[14] = buttonBorder[8][14];
              historyWindow[15] = buttonBorder[8][15];
              // width, height  + n to cover the borders.
              historyWindow[18] = historyWindowBorder[18];
              historyWindow[19] = historyWindowBorder[19];

              historyWindowBorder[12] = 0;
              historyWindowBorder[13] = 0;
              historyWindowBorder[14] = buttonBorder[8][14];
              historyWindowBorder[15] = buttonBorder[8][15];

              // Clear the window before.
              clearArea[8] = 0;
              clearArea[9] = 0;
              clearArea[10] = historyWindowBorder[14];
              clearArea[11] = historyWindowBorder[15];
              //
              //
              clearArea[14] = historyWindowBorder[18];
              clearArea[15] = historyWindowBorder[19];
              clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

              i = 0;
              j = 0;
              //while (i < ( (buttonBorder[4][16] * 4) + 20 + 1) ) {      // 5
              // Increasing the number and modulo division by a decimal place determines speed.
              while (i < 90000) {
                if (i % 100 == 0) {
                  // Clears the entire width of the history window.
                // might have to clear sections instead of the entire window
                  //clearArea[12] = (buttonBorder[4][16] * 4) + 20 + 2;
                  // y coordinate overflow
                  if (j + 5 < 256 ) {
                    clearArea[12] = j + 5;
                    clearArea[13] = 0;
                  }
                  else if ( j + 5 > 255 && j + 5 < 511 ) {
                    clearArea[12] = j + 5 - 255;
                    clearArea[13] = 1;
                  }
                  else if ( j + 5 > 510 && j + 5 < 766 ) {
                    clearArea[12] = j + 5 - 510;
                    clearArea[13] = 2;
                  }
                  else if ( j + 5 > 765 && j + 5 < 1021 ) {
                    clearArea[12] = j + 5 - 765;
                    clearArea[13] = 3;
                  }
                  else if ( j + 5 > 1020 && j + 5 < 1276 ) {
                    clearArea[12] = j + 5 - 1020;
                    clearArea[13] = 4;
                  }
                  else if ( j + 5 > 1275 && j + 5 < 1531 ) {
                    clearArea[12] = j + 5 - 1275;
                    clearArea[13] = 5;
                  }
                  else if ( j + 5 > 1530 && j + 5 < 1786 ) {
                    clearArea[12] = j + 5 - 1530;
                    clearArea[13] = 6;
                  }
                  else if ( j + 5 > 1785 && j + 5 < 2041 ) {
                    clearArea[12] = j + 5 - 1785;
                    clearArea[13] = 7;
                  }
                  else if ( j + 5 > 2040 && j + 5 < 2296 ) {
                    clearArea[12] = j + 5 - 2040;
                    clearArea[13] = 8;
                  }
                  else if ( j + 5 > 2295 && j + 5 < 2551 ) {
                    clearArea[12] = j + 5 - 2295;
                    clearArea[13] = 9;
                  }
                  clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
                  // y coordinate overflow
                  if (j < 256 ) {
                    historyWindowBorder[16] = j;
                    historyWindowBorder[17] = 0;
                  }
                  else if ( j > 255 && j < 511 ) {
                    historyWindowBorder[16] = j - 255;
                    historyWindowBorder[17] = 1;
                  }
                  else if ( j > 510 && j < 766 ) {
                    historyWindowBorder[16] = j - 510;
                    historyWindowBorder[17] = 2;
                  }
                  else if ( j > 765 && j < 1021 ) {
                    historyWindowBorder[16] = j - 765;
                    historyWindowBorder[17] = 3;
                  }
                  else if ( j > 1020 && j < 1276 ) {
                    historyWindowBorder[16] = j - 1020;
                    historyWindowBorder[17] = 4;
                  }
                  else if ( j > 1275 && j < 1531 ) {
                    historyWindowBorder[16] = j - 1275;
                    historyWindowBorder[17] = 5;
                  }
                  else if ( j > 1530 && j < 1786 ) {
                    historyWindowBorder[16] = j - 1530;
                    historyWindowBorder[17] = 6;
                  }
                  else if ( j > 1785 && j < 2041 ) {
                    historyWindowBorder[16] = j - 1785;
                    historyWindowBorder[17] = 7;
                  }
                  else if ( j > 2040 && j < 2296 ) {
                    historyWindowBorder[16] = j - 2040;
                    historyWindowBorder[17] = 8;
                  }
                  else if ( j > 2295 && j < 2551 ) {
                    historyWindowBorder[16] = j - 2295;
                    historyWindowBorder[17] = 9;
                  }
                  //printf("    i %d   j %d    x %d\n", i, j, ((buttonBorder[4][16] * 3) + 50 + 20 + 2) );
                  historyWindow[16] = historyWindowBorder[16];
                  historyWindow[17] = historyWindowBorder[17];
                  historyWindowWrite = write(sock, historyWindow, sizeof(historyWindow));
                  historyWindowBorderWrite = write(sock, historyWindowBorder, sizeof(historyWindowBorder));

                  if (j == ( (buttonBorder[4][16] * 3) + 50 + 21) ) {
                    break;
                  }

                  j++;
                  //printf("j %d  x %d %d\n", j, historyWindow[16], historyWindow[17]);
                }
                // Delays the graphic by consuming resources. Depends on 'X11' compared with
                // a different resource equation and assumes OS scaling.
                polyPoint[12] = 0;
                polyPoint[13] = 0;
                polyPoint[14] = 0;
                polyPoint[15] = 0;
                polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
                //printf("i %d\n", i);
                i++;
              }
////////////////////////

              // Remove the delay graphic polyPoint 'write()'.
              // Might not exist but X11 probably uses memory to count.
              clearArea[8] = 0;
              clearArea[9] = 0;
              clearArea[10] = 0;
              clearArea[11] = 0;
              clearArea[12] = 1;
              clearArea[13] = 0;
              clearArea[14] = 1;
              clearArea[15] = 0;
              clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

              // Scroll wheel track.
              // x coordinate overflow
              if ((historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 256 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10);
                scrollBackgroundPolyfill[13] = 0;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 255 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 511 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 255;
                scrollBackgroundPolyfill[13] = 1;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 510 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 766 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 510;
                scrollBackgroundPolyfill[13] = 2;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 765 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1021 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 765;
                scrollBackgroundPolyfill[13] = 3;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1020 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1276 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1020;
                scrollBackgroundPolyfill[13] = 4;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1275 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1531 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1275;
                scrollBackgroundPolyfill[13] = 5;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1530 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1786 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1530;
                scrollBackgroundPolyfill[13] = 6;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1785 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 2041 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1785;
                scrollBackgroundPolyfill[13] = 7;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 2040 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 2296 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 2040;
                scrollBackgroundPolyfill[13] = 8;
              }
              else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 2295 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 2551 ) {
                scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 2295;
                scrollBackgroundPolyfill[13] = 9;
              }

              scrollBackgroundPolyfill[14] = historyWindowBorder[14];
              scrollBackgroundPolyfill[15] = historyWindowBorder[15];

              scrollBackgroundPolyfill[16] = 10;
              scrollBackgroundPolyfill[17] = 0;
              scrollBackgroundPolyfill[18] = historyWindowBorder[18];
              scrollBackgroundPolyfill[19] = historyWindowBorder[19];
              scrollBackgroundPolyfillWrite = write(sock, scrollBackgroundPolyfill, sizeof(scrollBackgroundPolyfill));

              if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 256 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15);
                clearHistoryPolyfill[13] = 0;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 255 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 511 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 255;
                clearHistoryPolyfill[13] = 1;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 510 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 766 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 510;
                clearHistoryPolyfill[13] = 2;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 765 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1021 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 765;
                clearHistoryPolyfill[13] = 3;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1020 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1276 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1020;
                clearHistoryPolyfill[13] = 4;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1275 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1531 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1275;
                clearHistoryPolyfill[13] = 5;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1530 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1786 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1530;
                clearHistoryPolyfill[13] = 6;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1785 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 2041 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1785;
                clearHistoryPolyfill[13] = 7;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 2040 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 2296 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 2040;
                clearHistoryPolyfill[13] = 8;
              }
              else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 2295 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 2551 ) {
                clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 2295;
                clearHistoryPolyfill[13] = 9;
              }

              // y coordinate overflow
              if ((historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 256 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20;
                clearHistoryPolyfill[15] = 0;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 255 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 511 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 255;
                clearHistoryPolyfill[15] = 1;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 510 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 766 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 510;
                clearHistoryPolyfill[15] = 2;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 765 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1021 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 765;
                clearHistoryPolyfill[15] = 3;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1020 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1276 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1020;
                clearHistoryPolyfill[15] = 4;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1275 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1531 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1275;
                clearHistoryPolyfill[15] = 5;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1530 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1786 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1530;
                clearHistoryPolyfill[15] = 6;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1785 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 2041 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1785;
                clearHistoryPolyfill[15] = 7;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 2040 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 2296 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 2040;
                clearHistoryPolyfill[15] = 8;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 2295 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 2551 ) {
                clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 2295;
                clearHistoryPolyfill[15] = 9;
              }
              //
              clearHistoryPolyfill[16] = 50;
              clearHistoryPolyfill[17] = 0;
              clearHistoryPolyfill[18] = 20;
              clearHistoryPolyfill[19] = 0;
              //printf("  x %d %d  wd %d %d\n", clearHistoryPolyfill[12], clearHistoryPolyfill[13], clearHistoryPolyfill[16], clearHistoryPolyfill[17]);
              //clearHistoryPolyfill[8] = gcID.one + gcIDFour;
              clearHistoryPolyfillWrite = write(sock, clearHistoryPolyfill, sizeof(clearHistoryPolyfill));
              historyWindowBorderWrite = write(sock, historyWindowBorder, sizeof(historyWindowBorder));

              // 'write()' the 'Clear' text.
              // x coordinate overflow
              if (clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 256 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9;
                clearHistoryButton[1] = 0;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 255 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 511 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 255;
                clearHistoryButton[1] = 1;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 510 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 766 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 510;
                clearHistoryButton[1] = 2;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 765 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1021 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 765;
                clearHistoryButton[1] = 3;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1020 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1276 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1020;
                clearHistoryButton[1] = 4;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1275 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1531 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1275;
                clearHistoryButton[1] = 5;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1530 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1786 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1530;
                clearHistoryButton[1] = 6;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1785 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 2041 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1785;
                clearHistoryButton[1] = 7;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 2040 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 2296 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 2040;
                clearHistoryButton[1] = 8;
              }
              else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 2295 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 2551 ) {
                clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 2295;
                clearHistoryButton[1] = 9;
              }

              // y coordinate overflow
              if (clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 256 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12;
                clearHistoryButton[3] = 0;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 255 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 511 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 255;
                clearHistoryButton[3] = 1;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 510 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 766 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 510;
                clearHistoryButton[3] = 2;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 765 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1021 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 765;
                clearHistoryButton[3] = 3;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1020 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1276 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1020;
                clearHistoryButton[3] = 4;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1275 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1531 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1275;
                clearHistoryButton[3] = 5;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1530 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1786 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1530;
                clearHistoryButton[3] = 6;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1785 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 2041 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1785;
                clearHistoryButton[3] = 7;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 2040 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 2296 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 2040;
                clearHistoryButton[3] = 8;
              }
              else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 2295 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 2551 ) {
                clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 2295;
                clearHistoryButton[3] = 9;
              }
              clearIterator = 0;
              while (clearIterator < sizeof(clearHistoryText)) {
              //  printf("clearHistoryText[%d]  %c\n", clearIterator, clearHistoryText[clearIterator]);
                //printf("  eventCode 4 x %d %d\n", clearHistoryButton[0], clearHistoryButton[1]);
                //printf("  y %d %d\n", clearHistoryButton[2], clearHistoryButton[3]);
                clearHistory[12] = clearHistoryButton[0]; // X
                clearHistory[13] = clearHistoryButton[1];
                clearHistory[14] = clearHistoryButton[2]; // Y
                clearHistory[15] = clearHistoryButton[3];
                clearHistory[18] = clearHistoryText[clearIterator];  // The text strings (STRING8).
                clearHistoryWrite = write(sock, clearHistory, sizeof(clearHistory));
                clearHistory[12] += 7;
                // y coordinate overflow
                if (clearHistory[12] < 256 ) {
                  clearHistoryButton[0] = clearHistory[12];
                  clearHistoryButton[1] = clearHistory[13];
                }
                else if ( clearHistory[12] > 255 ) {
                  clearHistoryButton[0] = clearHistory[12] - 255;
                  clearHistoryButton[1] = clearHistory[13] + 1;
                }
                clearIterator++;
              }
///////////////
              // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
              i = 0;
              // When the amount of expressions exceed the vertical window.
              // Increments 'i' using length from 'keyInputAnswerLength[]' via 'm'.
              // The scroll up or down functionality is repeated in 'eventCode == 4' on
              // button press '4' or '5' indicating input from the scroll wheel.
              if (totalCalculations > visibleCalculations-2 && visibleCalculations != 0) {
                // 'scrollM' tracks the number of increasing starting 'm' to increment the starting length 'i'.
                m = scrollM;
                previousNewM = m-1;
                // Calculates the increased starting 'i'.
                while (previousNewM >= 0) {
                  //printf("  i %d  len %d  m %d    %c\n", i, keyInputAnswerLength[m], m, charKeyInputAnswer[i]);
                  i = (i + keyInputAnswerLength[previousNewM]);
                  previousNewM--;
                }
              }
              else {
                i = 0;
                m = 0;
              }

              // Decrease scroll button size every 'n' 'scrollM'
              // Button height and y coordinate is based on number of calculations over the window
          // doesnt totally work unless convert to int and divide or use powers of two
          // maximum calculations: 51
              //printf("visibleCalculations %d  totalCalculations %d\n", visibleCalculations, totalCalculations);
              if (totalCalculations > visibleCalculations-2 && visibleCalculations != 0) {

              scrollButtonHeight = (historyWindow[18] / ( totalCalculations - (visibleCalculations-1)));
              // x coordinate overflow
              if (historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 256 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10;
                scrollButtonPolyfill[13] = 0;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 255 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 511 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 255;
                scrollButtonPolyfill[13] = 1;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 510 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 766 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 510;
                scrollButtonPolyfill[13] = 2;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 765 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1021 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 765;
                scrollButtonPolyfill[13] = 3;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1020 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1276 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1020;
                scrollButtonPolyfill[13] = 4;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1275 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1531 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1275;
                scrollButtonPolyfill[13] = 5;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1530 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1786 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1530;
                scrollButtonPolyfill[13] = 6;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1785 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 2041 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1785;
                scrollButtonPolyfill[13] = 7;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 2040 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 2296 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 2040;
                scrollButtonPolyfill[13] = 8;
              }
              else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 2295 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 2551 ) {
                scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 2295;
                scrollButtonPolyfill[13] = 9;
              }
              // y coordinate overflow
              if (historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 256 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM );
                scrollButtonPolyfill[15] = 0;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 255 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 511 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 255;
                scrollButtonPolyfill[15] = 1;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 510 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 766 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 510;
                scrollButtonPolyfill[15] = 2;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 765 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1021 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 765;
                scrollButtonPolyfill[15] = 3;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1020 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1276 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1020;
                scrollButtonPolyfill[15] = 4;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1275 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1531 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1275;
                scrollButtonPolyfill[15] = 5;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1530 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1786 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1530;
                scrollButtonPolyfill[15] = 6;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1785 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 2041 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1785;
                scrollButtonPolyfill[15] = 7;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 2040 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 2296 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 2040;
                scrollButtonPolyfill[15] = 8;
              }
              else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 2295 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 2551 ) {
                scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 2295;
                scrollButtonPolyfill[15] = 9;
              }
                //printf("scrollM %d  div %d %d  window %d\n", scrollM, scrollButtonPolyfill[14], scrollButtonPolyfill[15], historyWindow[18]);
                scrollButtonPolyfill[16] = 10;
                scrollButtonPolyfill[17] = 0;
                scrollButtonPolyfill[18] = scrollButtonHeight;
                scrollButtonPolyfill[19] = 0;
                scrollButtonPolyfillWrite = write(sock, scrollButtonPolyfill, sizeof(scrollButtonPolyfill));
              }

              /////
              // y coordinate overflow
              if ((historyWindow[14] + (historyWindow[15] * 255) + 20) < 256 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20);
                keyInputText[15] = 0;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 255 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 511 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 255;
                keyInputText[15] = 1;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 510 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 766 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 510;
                keyInputText[15] = 2;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 765 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1021 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 765;
                keyInputText[15] = 3;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1020 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1276 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1020;
                keyInputText[15] = 4;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1275 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1531 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1275;
                keyInputText[15] = 5;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1530 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1786 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1530;
                keyInputText[15] = 6;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1785 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 2041 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1785;
                keyInputText[15] = 7;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 2040 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 2296 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 2040;
                keyInputText[15] = 8;
              }
              else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 2295 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 2551 ) {
                keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 2295;
                keyInputText[15] = 9;
              }
              // 'm' and 'n' are responsible for tracking current length and increasing y coordinate.
              n = 1;
              // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
              //i = 0;
              // Decreasing space between characters.
              j = 10;
              // Equation is 'historyWindow' right x coordinate minus the length of the char spacing.
              k = (10 * keyInputAnswerLength[m]) + 25;
              // 'write()' the history input/output arithmatic 'charKeyInputAnswer[]' in the 'historyWindow'.
              while (i < charKeyInputAnswerLength) {
                // x coordinate plus 'historyWindow' width minus the current expression's length * 10, plus 'j' for character spacing.
                previousKeyInput12 = (historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255) - k) + j;
                //previousKeyInput12 = historyWindow[12] + j;

// could probably delete this later
//previousKeyInput13 = historyWindow[13] + historyWindow[17];

                if (previousKeyInput12 < 255) {
                  keyInputText[12] = previousKeyInput12;
                  keyInputText[13] = 0;
                }
                // Overflow for the decreasing x coordinate.
                else if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
                  keyInputText[12] = previousKeyInput12 - 255;
                  keyInputText[13] = 1;
                }
                else if ( previousKeyInput12 > 510 && previousKeyInput12 < 766 ) {
                  keyInputText[12] = previousKeyInput12 - 510;
                  keyInputText[13] = 2;
                }
                else if ( previousKeyInput12 > 765 && previousKeyInput12 < 1021 ) {
                  keyInputText[12] = previousKeyInput12 - 765;
                  keyInputText[13] = 3;
                }
                else if ( previousKeyInput12 > 1020 && previousKeyInput12 < 1276 ) {
                  keyInputText[12] = previousKeyInput12 - 1020;
                  keyInputText[13] = 4;
                }
                else if ( previousKeyInput12 > 1275 && previousKeyInput12 < 1531 ) {
                  keyInputText[12] = previousKeyInput12 - 1275;
                  keyInputText[13] = 5;
                }
                else if ( previousKeyInput12 > 1530 && previousKeyInput12 < 1786 ) {
                  keyInputText[12] = previousKeyInput12 - 1530;
                  keyInputText[13] = 6;
                }
                else if ( previousKeyInput12 > 1785 && previousKeyInput12 < 2041 ) {
                  keyInputText[12] = previousKeyInput12 - 1785;
                  keyInputText[13] = 7;
                }
                else if ( previousKeyInput12 > 2040 && previousKeyInput12 < 2296 ) {
                  keyInputText[12] = previousKeyInput12 - 2040;
                  keyInputText[13] = 8;
                }
                else if ( previousKeyInput12 > 2295 && previousKeyInput12 < 2551 ) {
                  keyInputText[12] = previousKeyInput12 - 2295;
                  keyInputText[13] = 9;
                }

                // 'write()' if the text coordinate is greater than the left most text window boundary.
                // Left most text window boundary.
                if ( (keyInputText[13] > historyWindow[13]) || (keyInputText[13] == historyWindow[13] && keyInputText[12] >= historyWindow[12]) ) {
                  //printf("text %d %d  x coord %d %d\n", keyInputText[14], keyInputText[15], (historyWindow[14] + historyWindow[18]) - 255, 1);
                  //printf("y lim %d %d\n", historyWindow[14] + historyWindow[18] - 255, keyInputText[15]);
                  //printf("2nd lim %d %d\n", ((historyWindow[14] + historyWindow[18]) - 20) - 255, keyInputText[15] );
//                  if ( (keyInputText[15] < historyWindow[15]) || (keyInputText[15] == historyWindow[15] && keyInputText[14] <= ((historyWindow[14] + historyWindow[18]) - 20))) {
                  if ( (keyInputText[14] + (keyInputText[15] * 255) ) <= ( historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 ) {
                    // Vertical coordinate limit.
                    // The text string.
                    keyInputText[18] = charKeyInputAnswer[i];
                    //printf("%d %c  x %d\n", i, charKeyInputAnswer[i]);
                    keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
                  }
                }
                else {
                  //printf("  charSkip\n");
                  // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
                  //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
                //charSkip = 0;

                }
                // Increases the y coordinate when the current expression's length 'n' equals
                // that expression's length previously recorded on input with 'keyInputAnswerLength[m]'.
                // 'm' is increased and 'n' is reset as '0'. Space 'j' is also reset to '0'.
                //       m   0  1  2  3  4
                // '...l[m]' 5  7  6  ....
                //       n   5  7  6  ....
                if ( n == keyInputAnswerLength[m] ) {
                  m++;
                  // 'm' is ordered '1-n' height of the window. 'historyWindow' shifts text upward when
                  // 'scrollM' is greater than 0 and the difference 'm - scrollM' retains the vertical spacing.
                  if (scrollM > 0) {

                    if (( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 256 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) );
                      keyInputText[15] = 0;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 255 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 511 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 255;
                      keyInputText[15] = 1;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 510 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 766 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 510;
                      keyInputText[15] = 2;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 765 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1021 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 765;
                      keyInputText[15] = 3;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1020 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1276 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1020;
                      keyInputText[15] = 4;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1275 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1531 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1275;
                      keyInputText[15] = 5;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1530 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1786 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1530;
                      keyInputText[15] = 6;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1785 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 2041 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1785;
                      keyInputText[15] = 7;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 2040 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 2296 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 2040;
                      keyInputText[15] = 8;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 2295 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 2551 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 2295;
                      keyInputText[15] = 9;
                    }
                  }
                  else {
                    ////
                    if (( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 256 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) );
                      keyInputText[15] = 0;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 255 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 511 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 255;
                      keyInputText[15] = 1;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 510 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 766 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 510;
                      keyInputText[15] = 2;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 765 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1021 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 765;
                      keyInputText[15] = 3;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1020 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1276 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1020;
                      keyInputText[15] = 4;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1275 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1531 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1275;
                      keyInputText[15] = 5;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1530 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1786 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1530;
                      keyInputText[15] = 6;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1785 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 2041 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1785;
                      keyInputText[15] = 7;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 2040 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 2296 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 2040;
                      keyInputText[15] = 8;
                    }
                    else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 2295 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 2551 ) {
                      keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 2295;
                      keyInputText[15] = 9;
                    }
                    ////
                  }
                  // char spacing '10' * the length of the next expression.
                  k = (10 * keyInputAnswerLength[m]) + 25;
                  j = 0;
                  n = 0;
                }
                // Length of the current arithmatic (starts at '1').
                n++;
                // Entire historical char[].
                i++;
                // Space incrementer.
                j = j + 10;
              }
///////////////
            }  // Closes the 'historyCheck == 1'
          }    // Closes the 'j' == 42



////
































          // Check for the 'scrollBackgroundPolyfill' button click.
          // Changes the color to hover and increases or decreases the 'scrollM' integer that
          // controls the vertical scroll wheel y axis coordinate.
//          if (j == 0 && visibleCalculations != 0) {
//          if (j == 0 && totalCalculations > visibleCalculations-2) {
//printf("t %d  v %d\n", totalCalculations, visibleCalculations);
          if (totalCalculations > visibleCalculations) {
            if (historyCheck == 0) {
              // There are two conditionals to check if the mouse clicks above or below the scroll wheel on the
              // scrool wheel's background rectangle.

              // Mouse clicks above the scroll wheel
              x1LowCheck = 0;
              y1LowCheck = 0;
              x1HighCheck = 0;
              y1HighCheck = 0;
              x2LowCheck = 0;
              y2LowCheck = 0;
              x2HighCheck = 0;
              y2HighCheck = 0;
              //printf("x %d %d y %d %d width %d %d height %d %d\n", scrollBackgroundPolyfill[12], scrollBackgroundPolyfill[13], scrollBackgroundPolyfill[14], scrollBackgroundPolyfill[15], scrollBackgroundPolyfill[16], scrollBackgroundPolyfill[17], scrollBackgroundPolyfill[18], scrollBackgroundPolyfill[19]);
              // x2 low boundary
            // todo overflow
              if (responseWindowInput[25] >= scrollBackgroundPolyfill[13]) {
                x2LowCheck = 1;
                // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
                // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
                // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
                // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
                // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
                if (responseWindowInput[25] == scrollBackgroundPolyfill[13] && responseWindowInput[24] >= scrollBackgroundPolyfill[12]) {
                  x1LowCheck = 1;
                }
                else if (responseWindowInput[25] > scrollBackgroundPolyfill[13]) {
                  x1LowCheck = 1;
                }
              }
            // todo overflow does not account for [15] + [19]
              // High y coordinate above the scroll wheel for the background rectangle.
              // Low y coordinate for the button plus the difference between the button's y coordinate and the background's low y coordinate.
              scrollButtonHeightY1 = scrollButtonPolyfill[14] + (scrollButtonPolyfill[14] - scrollBackgroundPolyfill[14]);
              scrollButtonHeightY2 = scrollButtonPolyfill[15];
              //printf("yy %d %d\n", scrollButtonHeightY1, scrollButtonHeightY2);

              // 'y2' low is identical to the above explanation.
              if (responseWindowInput[27] >= scrollBackgroundPolyfill[15]) {
                y2LowCheck = 1;
                if (responseWindowInput[27] == scrollBackgroundPolyfill[15] && responseWindowInput[26] >= scrollBackgroundPolyfill[14]) {
                  y1LowCheck = 1;
                }
                else if (responseWindowInput[27] > scrollBackgroundPolyfill[15]) {
                  y1LowCheck = 1;
                }
              }
              // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
              // x2 high
              if (responseWindowInput[25] <= (scrollBackgroundPolyfill[13] + scrollBackgroundPolyfill[17]) ) {
                x2HighCheck = 1;
                if (responseWindowInput[25] == (scrollBackgroundPolyfill[13] + scrollBackgroundPolyfill[17]) && responseWindowInput[24] <= (scrollBackgroundPolyfill[12] + scrollBackgroundPolyfill[16]) ) {
                  x1HighCheck = 1;
                }
                else if (responseWindowInput[25] < (scrollBackgroundPolyfill[13] + scrollBackgroundPolyfill[17]) ) {
                  x1HighCheck = 1;
                }
              }
              // y2 high
              if (responseWindowInput[27] <= scrollButtonHeightY2 ) {
                y2HighCheck = 1;
                if (responseWindowInput[27] == scrollButtonHeightY2 && responseWindowInput[26] <= scrollButtonHeightY1 ) {
                  y1HighCheck = 1;
                }
                else if (responseWindowInput[27] < scrollButtonHeightY2 ) {
                  y1HighCheck = 1;
                }
              }
              //printf("%d %d %d %d %d %d %d %d\n", x1LowCheck, y1LowCheck, x1HighCheck, y1HighCheck, x2LowCheck, y2LowCheck, x2HighCheck, y2HighCheck);
              // If all the checks are true, the appropriate button is used for input.
              if (x2LowCheck == 1) {
                if (y2LowCheck == 1) {
                  if (x2HighCheck == 1) {
                    if (y2HighCheck == 1) {
                      if (x1LowCheck == 1) {
                        if (y1LowCheck == 1) {
                          if (x1HighCheck == 1) {
                            if (y1HighCheck == 1) {
                              // historyWindow is out, the button click is '44' for the scroll background.
                              if (historyCheck == 0) {
                                // Indicates the scroll background was pressed for eventCode 5 to rewrite the color.
                                scrollBackground = 1;
                                //printf("rectangle track\n");
                                // Changes the scroll background color to hover.

                                if (scrollM > 0) {
                                  scrollBackgroundPolyfill[8] = gcID.one;
                                  scrollM--;
                                }
                                else {
                                  scrollBackgroundPolyfill[8] = gcID.one + gcIDFour;
                                }
                                // Above the scroll wheel.
                                scrollBackgroundPolyfill[18] = scrollButtonPolyfill[14] - scrollBackgroundPolyfill[14];
                              //todo overflow scrollBackgroundPolyfill[19] = ;
                                scrollBackgroundPolyfillWrite = write(sock, scrollBackgroundPolyfill, sizeof(scrollBackgroundPolyfill));
                              }
                              // 'j' is the history/keyboard button.
                              //j = 44;
                              //printf("button '  %d  '\n", j);
                            }
                          }
                        }
                      }
                    }
                  }
                }
              }

              // 'j' is not a button.
              if (x2LowCheck == 0) {
                j = 0;
              }
              if (y2LowCheck == 0) {
                j = 0;
              }
              if (x2HighCheck == 0) {
                j = 0;
              }
              if (y2HighCheck == 0) {
                j = 0;
              }
              if (x1LowCheck == 0) {
                j = 0;
              }
              if (y1LowCheck == 0) {
                j = 0;
              }
              if (x1HighCheck == 0) {
                j = 0;
              }
              if (y1HighCheck == 0) {
                j = 0;
              }

              // Mouse clicks below the scroll wheel
              x1LowCheck = 0;
              y1LowCheck = 0;
              x1HighCheck = 0;
              y1HighCheck = 0;
              x2LowCheck = 0;
              y2LowCheck = 0;
              x2HighCheck = 0;
              y2HighCheck = 0;

              //printf("visibleCalculations %d  totalCalculations %d\n", visibleCalculations, totalCalculations);

              //printf("x %d %d y %d %d width %d %d height %d %d\n", scrollBackgroundPolyfill[12], scrollBackgroundPolyfill[13], scrollBackgroundPolyfill[14], scrollBackgroundPolyfill[15], scrollBackgroundPolyfill[16], scrollBackgroundPolyfill[17], scrollBackgroundPolyfill[18], scrollBackgroundPolyfill[19]);
              // x2 low boundary
            // todo overflow
              if (responseWindowInput[25] >= scrollBackgroundPolyfill[13]) {
                x2LowCheck = 1;
                // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
                // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
                // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
                // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
                // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
                if (responseWindowInput[25] == scrollBackgroundPolyfill[13] && responseWindowInput[24] >= scrollBackgroundPolyfill[12]) {
                  x1LowCheck = 1;
                }
                else if (responseWindowInput[25] > scrollBackgroundPolyfill[13]) {
                  x1LowCheck = 1;
                }
              }
            // todo overflow does not account for [15] + [19]
              // y limit is the height of the window.
              scrollButtonHeightY1 = historyWindow[14] + historyWindow[18];
              scrollButtonHeightY2 = historyWindow[14];
              //printf("yy %d %d\n", scrollButtonHeightY1, scrollButtonHeightY2);

              // 'y2' low is identical to the above explanation.
              if (responseWindowInput[27] >= scrollBackgroundPolyfill[15]) {
                y2LowCheck = 1;
                if (responseWindowInput[27] == scrollBackgroundPolyfill[15] && responseWindowInput[26] >= (scrollBackgroundPolyfill[14] + scrollButtonPolyfill[18]) ) {
                  y1LowCheck = 1;
                }
                else if (responseWindowInput[27] > scrollBackgroundPolyfill[15]) {
                  y1LowCheck = 1;
                }
              }
              // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
              // x2 high
              if (responseWindowInput[25] <= (scrollBackgroundPolyfill[13] + scrollBackgroundPolyfill[17]) ) {
                x2HighCheck = 1;
                if (responseWindowInput[25] == (scrollBackgroundPolyfill[13] + scrollBackgroundPolyfill[17]) && responseWindowInput[24] <= (scrollBackgroundPolyfill[12] + scrollBackgroundPolyfill[16]) ) {
                  x1HighCheck = 1;
                }
                else if (responseWindowInput[25] < (scrollBackgroundPolyfill[13] + scrollBackgroundPolyfill[17]) ) {
                  x1HighCheck = 1;
                }
              }
              // y2 high
              if (responseWindowInput[27] <= scrollButtonHeightY2 ) {
                y2HighCheck = 1;
                if (responseWindowInput[27] == scrollButtonHeightY2 && responseWindowInput[26] <= scrollButtonHeightY1 ) {
                  y1HighCheck = 1;
                }
                else if (responseWindowInput[27] < scrollButtonHeightY2 ) {
                  y1HighCheck = 1;
                }
              }
              //printf("%d %d %d %d %d %d %d %d\n", x1LowCheck, y1LowCheck, x1HighCheck, y1HighCheck, x2LowCheck, y2LowCheck, x2HighCheck, y2HighCheck);
              // If all the checks are true, the appropriate button is used for input.
              if (x2LowCheck == 1) {
                if (y2LowCheck == 1) {
                  if (x2HighCheck == 1) {
                    if (y2HighCheck == 1) {
                      if (x1LowCheck == 1) {
                        if (y1LowCheck == 1) {
                          if (x1HighCheck == 1) {
                            if (y1HighCheck == 1) {
                              // historyWindow is out, the button click is '44' for the scroll background.
                              if (historyCheck == 0) {
                                // Indicates the scroll background was pressed for eventCode 5 to rewrite the color.
                                scrollBackground = 1;
                                //printf("rectangle track\n");
                                if (scrollM < ((totalCalculations - 1) - (visibleCalculations - 1)) ) {
                                  scrollBackgroundPolyfill[8] = gcID.one;
                                  scrollM++;
                                }
                                else {
                                  scrollBackgroundPolyfill[8] = gcID.one + gcIDFour;
                                }
                              // todo overflow
                                // top of button y axis plus button height
                                if ( ( scrollButtonPolyfill[14] + scrollButtonPolyfill[18] ) > 255) {
                                  scrollBackgroundPolyfill[14] = (scrollButtonPolyfill[14] + scrollButtonPolyfill[18]) - 255;
                                  scrollBackgroundPolyfill[15] = scrollButtonPolyfill[15] + 1;
                                }
                                else {
                                  scrollBackgroundPolyfill[14] = scrollButtonPolyfill[14] + scrollButtonPolyfill[18];
                                  scrollBackgroundPolyfill[15] = scrollButtonPolyfill[15];
                                }
                                // Height is the ifference between bottom y axis of window and bottom y of the button.
                                scrollBackgroundPolyfill[18] = historyWindow[14] + historyWindow[18] - ( scrollButtonPolyfill[14] + scrollButtonPolyfill[18] );
                              //todo overflow scrollBackgroundPolyfill[19] = ;
                                scrollBackgroundPolyfillWrite = write(sock, scrollBackgroundPolyfill, sizeof(scrollBackgroundPolyfill));
                              }
                              // 'j' is the history/keyboard button.
                              //j = 44;
                              //printf("button '  %d  '\n", j);
                            }
                          }
                        }
                      }
                    }
                  }
                }
              }
              // 'j' is not a button.
              if (x2LowCheck == 0) {
                j = 0;
              }
              if (y2LowCheck == 0) {
                j = 0;
              }
              if (x2HighCheck == 0) {
                j = 0;
              }
              if (y2HighCheck == 0) {
                j = 0;
              }
              if (x1LowCheck == 0) {
                j = 0;
              }
              if (y1LowCheck == 0) {
                j = 0;
              }
              if (x1HighCheck == 0) {
                j = 0;
              }
              if (y1HighCheck == 0) {
                j = 0;
              }
            } // Closes 'historyCheck == 0'
          }   // Closes 'if j == 0' check for 'j == 44' scroll background.

///////////////////////////////
///////////////////////////////

          // Check for the scroll button
          if (j == 0) {
            x1LowCheck = 0;
            y1LowCheck = 0;
            x1HighCheck = 0;
            y1HighCheck = 0;
            x2LowCheck = 0;
            y2LowCheck = 0;
            x2HighCheck = 0;
            y2HighCheck = 0;


            //printf("visibleCalculations %d  totalCalculations %d\n", visibleCalculations, totalCalculations);

            //printf("x %d %d y %d %d width %d %d height %d %d\n", scrollButtonPolyfill[12], scrollButtonPolyfill[13], scrollButtonPolyfill[14], scrollButtonPolyfill[15], scrollButtonPolyfill[16], scrollButtonPolyfill[17], scrollButtonPolyfill[18], scrollButtonPolyfill[19]);
            // x2 low boundary
          // todo overflow
            if (responseWindowInput[25] >= scrollButtonPolyfill[13]) {
              x2LowCheck = 1;
              // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
              // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
              // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
              // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
              // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
              if (responseWindowInput[25] == scrollButtonPolyfill[13] && responseWindowInput[24] >= scrollButtonPolyfill[12]) {
                x1LowCheck = 1;
              }
              else if (responseWindowInput[25] > scrollButtonPolyfill[13]) {
                x1LowCheck = 1;
              }
            }
///////////////////////
          // todo overflow does not account for [15] + [19]
            // First y low and high are not converted.
            if ( scrollButtonPolyfill[14] + scrollButtonPolyfill[18] > 255 ) {
              scrollButtonHeightY1 = (scrollButtonPolyfill[14] + scrollButtonPolyfill[18]) - 255;
              scrollButtonHeightY2 = scrollButtonPolyfill[15] + 1;
            }
            else {
              scrollButtonHeightY1 = (scrollButtonPolyfill[14] + scrollButtonPolyfill[18]);
              scrollButtonHeightY2 = scrollButtonPolyfill[15];
            }

            // 'y2' low is identical to the above explanation.
            if (responseWindowInput[27] >= scrollButtonPolyfill[15]) {
              y2LowCheck = 1;
              if (responseWindowInput[27] == scrollButtonPolyfill[15] && responseWindowInput[26] >= scrollButtonPolyfill[14]) {
                y1LowCheck = 1;
              }
              else if (responseWindowInput[27] > scrollButtonPolyfill[15]) {
                y1LowCheck = 1;
              }
            }
            // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
            // x2 high
            if (responseWindowInput[25] <= (scrollButtonPolyfill[13] + scrollButtonPolyfill[17]) ) {
              x2HighCheck = 1;
              if (responseWindowInput[25] == (scrollButtonPolyfill[13] + scrollButtonPolyfill[17]) && responseWindowInput[24] <= (scrollButtonPolyfill[12] + scrollButtonPolyfill[16]) ) {
                x1HighCheck = 1;
              }
              else if (responseWindowInput[25] < (scrollButtonPolyfill[13] + scrollButtonPolyfill[17]) ) {
                x1HighCheck = 1;
              }
            }
            // y2 high
          // todo overflow
            if (responseWindowInput[27] <= scrollButtonHeightY2 ) {
              y2HighCheck = 1;
              if (responseWindowInput[27] == scrollButtonHeightY2 && responseWindowInput[26] <= scrollButtonHeightY1 ) {
                y1HighCheck = 1;
              }
              else if (responseWindowInput[27] < scrollButtonHeightY2 ) {
                y1HighCheck = 1;
              }
            }
//            printf("%d %d %d %d %d %d %d %d\n", x1LowCheck, y1LowCheck, x1HighCheck, y1HighCheck, x2LowCheck, y2LowCheck, x2HighCheck, y2HighCheck);

            // If all the checks are true, the appropriate button is used for input.
            if (x2LowCheck == 1) {
              if (y2LowCheck == 1) {
                if (x2HighCheck == 1) {
                  if (y2HighCheck == 1) {
                    if (x1LowCheck == 1) {
                      if (y1LowCheck == 1) {
                        if (x1HighCheck == 1) {
                          if (y1HighCheck == 1) {
                            // historyWindow is out, the button click is '43' for the scroll button.
                            if (historyCheck == 0) {
                              // Indicates the scroll button was pressed for eventCode 6 to rewrite the coordinates.
                              scrollButtonRelease = 1;
                              // Changes the scroll button color to hover.
                              scrollButtonPolyfill[8] = gcID.one;
                              scrollButtonPolyfillWrite = write(sock, scrollButtonPolyfill, sizeof(scrollButtonPolyfill));
                            }
                            // 'j' is the history/keyboard button.
                            j = 43;
                            //printf("button '  %d  '\n", j);
                          }
                        }
                      }
                    }
                  }
                }
              }
            }

            // 'j' is not a button.
            if (x2LowCheck == 0) {
              j = 0;
            }
            if (y2LowCheck == 0) {
              j = 0;
            }
            if (x2HighCheck == 0) {
              j = 0;
            }
            if (y2HighCheck == 0) {
              j = 0;
            }
            if (x1LowCheck == 0) {
              j = 0;
            }
            if (y1LowCheck == 0) {
              j = 0;
            }
            if (x1HighCheck == 0) {
              j = 0;
            }
            if (y1HighCheck == 0) {
              j = 0;
            }
          } // Closes 'if j == 0' check for 'j == 43' scroll button.
        }      // Closes the (button == 1)
        ///////////////////////////
        // Scroll wheel changes the height and y coordinate.
        // There's another above when the history button is clicked and two below
        // for eventCode == 6 hover and the first 'n' depending on window height 'write()' to the window.
        else if (button == 4 || button == 5) {
          // 'write()' the 'charKeyInputAnswer[i]' in the history window.
          if (historyCheck == 0) {

/*
            // Clear the previous 'historyWindow' contents and 'write()'
            // Redefine the 'clearArea' opcode 61 packet to the current specifications.
            // XY coordinates.
            clearArea[8] = historyWindow[12];
            clearArea[9] = historyWindow[13];
            clearArea[10] = historyWindow[14];
            clearArea[11] = historyWindow[15];
            // Width and height.
            clearArea[12] = historyWindow[16];
            clearArea[13] = historyWindow[17];
            clearArea[14] = historyWindow[18];
            clearArea[15] = historyWindow[19];
            clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
            // x, y
            historyWindow[12] = 0;
            historyWindow[13] = 0;
            historyWindow[14] = buttonBorder[8][14];
            historyWindow[15] = buttonBorder[8][15];
            // width, height  + n to cover the borders.
            historyWindow[16] = (buttonBorder[4][16] * 4) + 20 + 2;
            historyWindow[17] = buttonBorder[4][17];
            historyWindow[18] = (buttonBorder[4][18] * 3) + 20 + 2; // Number of buttons plus the two vertical gaps.
            historyWindow[19] = buttonBorder[4][19];
            historyWindowWrite = write(sock, historyWindow, sizeof(historyWindow));

            // Scroll wheel track.
          //todo overflow
            // There is a 'write()' above and below the scroll wheel.
            scrollBackgroundPolyfill[12] = historyWindowBorder[12] + historyWindowBorder[16] - 10;
            scrollBackgroundPolyfill[13] = historyWindowBorder[13];
            scrollBackgroundPolyfill[14] = historyWindowBorder[14];
            scrollBackgroundPolyfill[15] = historyWindowBorder[15];
            scrollBackgroundPolyfill[16] = 10;
            scrollBackgroundPolyfill[17] = 0;
            scrollBackgroundPolyfill[18] = historyWindowBorder[18];
            scrollBackgroundPolyfill[19] = historyWindowBorder[19];
            scrollBackgroundPolyfillWrite = write(sock, scrollBackgroundPolyfill, sizeof(scrollBackgroundPolyfill));

            // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
            i = 0;
            // When the amount of expressions exceed the vertical window.
            // Increments 'i' using length from 'keyInputAnswerLength[]' via 'm'.
            // The scroll up or down functionality is repeated in 'eventCode == 4' on
            // button press '4' or '5' indicating input from the scroll wheel.
            if (totalCalculations > visibleCalculations-2 && visibleCalculations != 0) {
              // 'scrollM' tracks the number of increasing starting 'm' to increment the starting length 'i'.
              // Scroll up and reveal previous calculations.
              //printf("scrollM %d   %d\n", scrollM, );
              // Increase 'scrollM' if it is less than the invisible calculations.
              if (button == 5 && scrollM < ( (totalCalculations-1) - (visibleCalculations-1) )) {
                scrollM++;
              }
              // Scroll down and reveal more new calculations.
              else if (button == 4 && scrollM > 0) {
                scrollM--;
              }
              m = scrollM;
              previousNewM = m-1;
              // Calculates the increased starting 'i'.
              while (previousNewM >= 0) {
                //printf("  i %d  len %d  m %d    %c\n", i, keyInputAnswerLength[m], m, charKeyInputAnswer[i]);
                i = (i + keyInputAnswerLength[previousNewM]);
                previousNewM--;
              }
            }
            else {
              i = 0;
              m = 0;
            }
            // Clear history background fill.
          // todo overflow
            //printf("X %d %d wd %d %d\n", historyWindow[12], historyWindow[13], historyWindow[16], historyWindow[17]);

                                    //  historyWindow /2                          scroll background and 1/2 width of the clear button
            clearHistoryPolyfill[12] = ((historyWindow[12] + historyWindow[16]) / 2) - 10 - 15;
            clearHistoryPolyfill[13] = historyWindow[13];

            if ( ((historyWindow[14] + historyWindow[18]) - 20) > 255) {
            clearHistoryPolyfill[14] = ((historyWindow[14] + historyWindow[18]) - 20) - 255;
            clearHistoryPolyfill[15] = historyWindow[15] + 1;
            }
            else {
            clearHistoryPolyfill[14] = (historyWindow[14] + historyWindow[18]) - 20;
            clearHistoryPolyfill[15] = historyWindow[15];
            }
            clearHistoryPolyfill[16] = 50;
            clearHistoryPolyfill[17] = 0;
            clearHistoryPolyfill[18] = 20;
            clearHistoryPolyfill[19] = 0;
            //printf("  x %d %d  wd %d %d\n", clearHistoryPolyfill[12], clearHistoryPolyfill[13], clearHistoryPolyfill[16], clearHistoryPolyfill[17]);
            //clearHistoryPolyfill[8] = gcID.one + gcIDFour;
            clearHistoryPolyfillWrite = write(sock, clearHistoryPolyfill, sizeof(clearHistoryPolyfill));
            // 'write()' the 'Clear' text.
            clearIterator = 0;
            // todo overflow
            if (clearHistoryPolyfill[12] + 9 > 255) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + 9 - 255;
              clearHistoryButton[1] = clearHistoryPolyfill[13] + 1;
            }
            else {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + 9;
              clearHistoryButton[1] = clearHistoryPolyfill[13];
            }
            if (clearHistoryPolyfill[14] + 10 > 255) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + 12 - 255;
              clearHistoryButton[3] = clearHistoryPolyfill[15] + 1;
            }
            else {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + 12;
              clearHistoryButton[3] = clearHistoryPolyfill[15];
            }

            while (clearIterator < sizeof(clearHistoryText)) {
            //  printf("clearHistoryText[%d]  %c\n", clearIterator, clearHistoryText[clearIterator]);
              //printf("  eventCode 4 x %d %d\n", clearHistoryButton[0], clearHistoryButton[1]);
              //printf("  y %d %d\n", clearHistoryButton[2], clearHistoryButton[3]);

              clearHistory[12] = clearHistoryButton[0]; // X
              clearHistory[13] = clearHistoryButton[1];
              clearHistory[14] = clearHistoryButton[2]; // Y
              clearHistory[15] = clearHistoryButton[3];
              clearHistory[18] = clearHistoryText[clearIterator];  // The text strings (STRING8).
              clearHistoryWrite = write(sock, clearHistory, sizeof(clearHistory));

              clearHistoryButton[0] += 7;
            // todo overflow
              if (clearHistoryButton[0] > 255) {
                clearHistoryButton[0] -= 255;
                clearHistoryButton[1] += 1;
              }
              //else {
                //;
              //}

              clearIterator++;
            }
            // todo xy overflow
            // Decrease scroll button size every 'n' 'scrollM'
            // Button height and y coordinate is based on number of calculations over the window
        // char number doesnt totally work unless convert to int and divide or use powers of two
        // maximum calculations: 51
///////////////
            if (totalCalculations > visibleCalculations && visibleCalculations != 0) {
              scrollButtonHeight = (historyWindow[18] / (totalCalculations - (visibleCalculations-1)));
              scrollButtonPolyfill[12] = historyWindow[12] + historyWindow[16] - 10;
              scrollButtonPolyfill[13] = historyWindow[13];
              if (historyWindow[14] + ( scrollButtonHeight * scrollM ) > 255) {
                scrollButtonPolyfill[14] = (historyWindow[14] + ( scrollButtonHeight * scrollM )) - 255;
                scrollButtonPolyfill[15] = historyWindow[15] + 1;
              }
              else {
                scrollButtonPolyfill[14] = historyWindow[14] + ( scrollButtonHeight * scrollM );
                scrollButtonPolyfill[15] = historyWindow[15];
              }
              scrollButtonPolyfill[16] = 10;
              scrollButtonPolyfill[17] = 0;
              scrollButtonPolyfill[18] = scrollButtonHeight;
              scrollButtonPolyfill[19] = 0;
              scrollButtonPolyfillWrite = write(sock, scrollButtonPolyfill, sizeof(scrollButtonPolyfill));
            }
            // Don't 'write()' the scroll button.
            else {
              scrollButtonHeight = 0;
            }
            // Initial 'y' coordinate. Incremented after every arithmatic in the loop.
            // Overflow for the initial y coordinate
            if ((historyWindow[14] + 20 ) > 255) {
              keyInputText[14] = ( historyWindow[14] + 20 ) - 255;
              keyInputText[15] = historyWindow[15] + 1 ;
            }
            else {
              keyInputText[14] = historyWindow[14] + 20;
              keyInputText[15] = historyWindow[15];
            }
            // 'm' and 'n' are responsible for tracking current length and increasing y coordinate.
            n = 1;
            // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
            //i = 0;
            // Decreasing space between characters.
            j = 10;
            // Equation is 'historyWindow' right x coordinate minus the length of the char spacing.
            k = (10 * keyInputAnswerLength[m]) + 25;
            // 'write()' the history input/output arithmatic 'charKeyInputAnswer[]' in the 'historyWindow'.
            while (i < charKeyInputAnswerLength) {
              // x coordinate plus 'historyWindow' width minus the current expression's length * 10, plus 'j' for character spacing.
              previousKeyInput12 = (historyWindow[12] + historyWindow[16] - k) + j;
              //previousKeyInput12 = historyWindow[12] + j;
              previousKeyInput13 = historyWindow[13] + historyWindow[17];

              // Overflow for the decreasing x coordinate.
              if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
                keyInputText[12] = previousKeyInput12 - 255;
                keyInputText[13] = previousKeyInput13 + 1;
              }
              else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
                keyInputText[12] = previousKeyInput12;
                keyInputText[13] = previousKeyInput13;
              }
              else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
                keyInputText[12] = previousKeyInput12 + 255;
                keyInputText[13] = previousKeyInput13 - 1;
              }
              else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
                keyInputText[12] = previousKeyInput12 + 510;
                keyInputText[13] = previousKeyInput13 - 2;
              }
              else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
                keyInputText[12] = previousKeyInput12 + 765;
                keyInputText[13] = previousKeyInput13 - 3;
              }
              else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
                keyInputText[12] = previousKeyInput12 + 1020;
                keyInputText[13] = previousKeyInput13 - 4;
              }
              else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
                keyInputText[12] = previousKeyInput12 + 1275;
                keyInputText[13] = previousKeyInput13 - 5;
              }
              else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
                keyInputText[12] = previousKeyInput12 + 1530;
                keyInputText[13] = previousKeyInput13 - 6;
              }
              else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
                keyInputText[12] = previousKeyInput12 + 1785;
                keyInputText[13] = previousKeyInput13 - 7;
              }
              else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
                keyInputText[12] = previousKeyInput12 + 2040;
                keyInputText[13] = previousKeyInput13 - 8;
              }
              else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
                keyInputText[12] = previousKeyInput12 + 2295;
                keyInputText[13] = previousKeyInput13 - 9;
              }
              // 'write()' if the text coordinate is greater than the left most text window boundary.
              // Left most text window boundary.
              if ( (keyInputText[13] > historyWindow[13]) || (keyInputText[13] == historyWindow[13] && keyInputText[12] >= historyWindow[12]) ) {
                if ( (keyInputText[15] < 1) || (keyInputText[15] == 1 && keyInputText[14] <= ((historyWindow[14] + historyWindow[18]) - 255 - 20))) {
                  // The text string.
                  keyInputText[18] = charKeyInputAnswer[i];
                  //printf("%d %c  x %d\n", i, charKeyInputAnswer[i]);
                  keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
                }
              }
              else {

                //printf("  charSkip\n");
                // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
                //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
              //charSkip = 0;

              }
              // Increases the y coordinate when the current expression's length 'n' equals
              // that expression's length previously recorded on input with 'keyInputAnswerLength[m]'.
              // 'm' is increased and 'n' is reset as '0'. Space 'j' is also reset to '0'.
              //       m   0  1  2  3  4
              // '...l[m]' 5  7  6  ....
              //       n   5  7  6  ....
              if ( n == keyInputAnswerLength[m] ) {
                //printf("i %d  n %d  %d\n", i, n, keyInputAnswerLength[m]);
                //printf("    n %d  m %d  len %d\n", n, m, keyInputAnswerLength[m]);
                m++;
                // 'm' is ordered '1-n' height of the window. 'historyWindow' shifts text upward when
                // 'scrollM' is greater than 0 and the difference 'm - scrollM' retains the vertical spacing.
                if (scrollM > 0) {
                  if ((historyWindow[14] + 20 + ((m - scrollM) * 20) ) > 255) {
                    keyInputText[14] = ( historyWindow[14] + 20 + ((m - scrollM) * 20) ) - 255;
                    keyInputText[15] = historyWindow[15] + 1 ;
                  }
                  else {
                    keyInputText[14] = historyWindow[14] + 20 + ((m - scrollM) * 20);
                    keyInputText[15] = historyWindow[15];
                  }
                }
                else {
                  if ((historyWindow[14] + 20 + (m * 20) ) > 255) {
                    keyInputText[14] = ( historyWindow[14] + 20 + (m * 20) ) - 255;
                    keyInputText[15] = historyWindow[15] + 1 ;
                  }
                  else {
                    keyInputText[14] = historyWindow[14] + 20 + (m * 20);
                    keyInputText[15] = historyWindow[15];
                  }
                }
                // char spacing '10' * the length of the next expression.
                k = (10 * keyInputAnswerLength[m]) + 25;
                j = 0;
                n = 0;
              }
              // Length of the current arithmatic (starts at '1').
              n++;
              // Entire historical char[].
              i++;
              // Space incrementer.
              j = j + 10;
            }
            // 'write()' border after/over the scroll wheel. Otherwise the wheel blocks the border.
            historyWindowBorder[12] = 0;
            historyWindowBorder[13] = 0;
            historyWindowBorder[14] = buttonBorder[8][14];
            historyWindowBorder[15] = buttonBorder[8][15];
            historyWindowBorder[16] = (buttonBorder[4][16] * 4) + 20 + 2;
            historyWindowBorder[17] = buttonBorder[4][17];
            historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 20 + 2;
            historyWindowBorder[19] = buttonBorder[4][19];
            historyWindowBorderWrite = write(sock, historyWindowBorder, sizeof(historyWindowBorder));
*/
          } // Closes the 'historyCheck == 0'
        }   // Closes the 'if (button == 4 || button == 5)'
        j = 0;
      }          // 'if'       event code 4 else close

      // This is when the mouse button is released 'eventCode'.
        // 'charSkip' is '0' or the input window is full.
      else if (eventCode == 5) {


/*

        // 'historyWindow' is out.
        if (historyCheck == 0) {

          // Scroll button movement occurs in two places besides 'button==4 or 5' and is rewritten here:
          // 0) 'scrollButtonRelease' increments 'scrollM' on click in 'eventCode == 4'.
          // 1) 'scrollBackground' increments 'scrollM' on mouse movement in 'eventCode == 6'.

          // 'write()' the regular scroll button color.
          if (scrollButtonRelease == 1) {
            scrollButtonRelease = 0;
            scrollButtonPolyfill[8] = gcID.one + gcIDFour;
            scrollButtonPolyfillWrite = write(sock, scrollButtonPolyfill, sizeof(scrollButtonPolyfill));
            printf("not scroll wheel %d\n", scrollButtonRelease);
          }
/////////////////////
// historyCheck == 1 + enter 12 calculations + historyCheck == 0 == click scroll background not working
// ctrl + w
// if (responseWindowInput[27] < eventCodeSixScroll15 || ( responseWindowInput[27] == eventCodeSixScroll15 && responseWindowInput[26] < eventCodeSixScroll14 )  ) {

          // Clear the previous 'historyWindow' contents and 'write()'
          // Redefine the 'clearArea' opcode 61 packet to the current specifications.
          // XY coordinates.
          clearArea[8] = historyWindow[12];
          clearArea[9] = historyWindow[13];
          clearArea[10] = historyWindow[14];
          clearArea[11] = historyWindow[15];
          // Width and height.
          clearArea[12] = historyWindow[16];
          clearArea[13] = historyWindow[17];
          clearArea[14] = historyWindow[18];
          clearArea[15] = historyWindow[19];
          clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
          // x, y
          historyWindow[12] = 0;
          historyWindow[13] = 0;
          historyWindow[14] = buttonBorder[8][14];
          historyWindow[15] = buttonBorder[8][15];
          // width, height  + n to cover the borders.
          historyWindow[16] = (buttonBorder[4][16] * 4) + 20 + 2;
          historyWindow[17] = buttonBorder[4][17];
          historyWindow[18] = (buttonBorder[4][18] * 3) + 20 + 2; // Number of buttons plus the two vertical gaps.
          historyWindow[19] = buttonBorder[4][19];
          historyWindowWrite = write(sock, historyWindow, sizeof(historyWindow));

          // Scroll wheel track.
        //todo overflow
          scrollBackgroundPolyfill[12] = historyWindowBorder[12] + historyWindowBorder[16] - 10;
          scrollBackgroundPolyfill[13] = historyWindowBorder[13];
          scrollBackgroundPolyfill[16] = 10;
          scrollBackgroundPolyfill[17] = 0;
          scrollBackgroundPolyfill[8] = gcID.one + gcIDFour;
          scrollBackgroundPolyfill[14] = historyWindowBorder[14];
          scrollBackgroundPolyfill[15] = historyWindowBorder[15];
          scrollBackgroundPolyfill[18] = historyWindowBorder[18];
          scrollBackgroundPolyfill[19] = historyWindowBorder[19];
          scrollBackgroundPolyfillWrite = write(sock, scrollBackgroundPolyfill, sizeof(scrollBackgroundPolyfill));

          // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
          i = 0;
          // When the amount of expressions exceed the vertical window.
          // Increments 'i' using length from 'keyInputAnswerLength[]' via 'm'.
          // The scroll up or down functionality is repeated in 'eventCode == 4' on
          // button press '4' or '5' indicating input from the scroll wheel.
          if (totalCalculations > visibleCalculations-2 && visibleCalculations != 0) {
            // 'scrollM' tracks the number of increasing starting 'm' to increment the starting length 'i'.
            m = scrollM;
            previousNewM = m-1;
            // Calculates the increased starting 'i'.
            while (previousNewM >= 0) {
              //printf("  i %d  len %d  m %d    %c\n", i, keyInputAnswerLength[m], m, charKeyInputAnswer[i]);
              i = (i + keyInputAnswerLength[previousNewM]);
              previousNewM--;
            }
          }
          else {
            i = 0;
            m = 0;
          }
          //printf("i %d  total len %d\n", i, charKeyInputAnswerLength);

          // Clear history background fill.
        // todo overflow
          //printf("X %d %d wd %d %d\n", historyWindow[12], historyWindow[13], historyWindow[16], historyWindow[17]);
                                  //  historyWindow /2                          scroll background and 1/2 width of the clear button
          clearHistoryPolyfill[12] = ((historyWindow[12] + historyWindow[16]) / 2) - 10 - 15;
          clearHistoryPolyfill[13] = historyWindow[13];

          if ( ((historyWindow[14] + historyWindow[18]) - 20) > 255) {
          clearHistoryPolyfill[14] = ((historyWindow[14] + historyWindow[18]) - 20) - 255;
          clearHistoryPolyfill[15] = historyWindow[15] + 1;
          }
          else {
          clearHistoryPolyfill[14] = (historyWindow[14] + historyWindow[18]) - 20;
          clearHistoryPolyfill[15] = historyWindow[15];
          }
          clearHistoryPolyfill[16] = 50;
          clearHistoryPolyfill[17] = 0;
          clearHistoryPolyfill[18] = 20;
          clearHistoryPolyfill[19] = 0;
          //printf("  x %d %d  wd %d %d\n", clearHistoryPolyfill[12], clearHistoryPolyfill[13], clearHistoryPolyfill[16], clearHistoryPolyfill[17]);
          //clearHistoryPolyfill[8] = gcID.one + gcIDFour;
          clearHistoryPolyfillWrite = write(sock, clearHistoryPolyfill, sizeof(clearHistoryPolyfill));
          // 'write()' the 'Clear' text.
          clearIterator = 0;
          // todo overflow
          if (clearHistoryPolyfill[12] + 9 > 255) {
            clearHistoryButton[0] = clearHistoryPolyfill[12] + 9 - 255;
            clearHistoryButton[1] = clearHistoryPolyfill[13] + 1;
          }
          else {
            clearHistoryButton[0] = clearHistoryPolyfill[12] + 9;
            clearHistoryButton[1] = clearHistoryPolyfill[13];
          }
          if (clearHistoryPolyfill[14] + 10 > 255) {
            clearHistoryButton[2] = clearHistoryPolyfill[14] + 12 - 255;
            clearHistoryButton[3] = clearHistoryPolyfill[15] + 1;
          }
          else {
            clearHistoryButton[2] = clearHistoryPolyfill[14] + 12;
            clearHistoryButton[3] = clearHistoryPolyfill[15];
          }

          while (clearIterator < sizeof(clearHistoryText)) {
          //  printf("clearHistoryText[%d]  %c\n", clearIterator, clearHistoryText[clearIterator]);
            //printf("  eventCode 4 x %d %d\n", clearHistoryButton[0], clearHistoryButton[1]);
            //printf("  y %d %d\n", clearHistoryButton[2], clearHistoryButton[3]);

            clearHistory[12] = clearHistoryButton[0]; // X
            clearHistory[13] = clearHistoryButton[1];
            clearHistory[14] = clearHistoryButton[2]; // Y
            clearHistory[15] = clearHistoryButton[3];
            clearHistory[18] = clearHistoryText[clearIterator];  // The text strings (STRING8).
            clearHistoryWrite = write(sock, clearHistory, sizeof(clearHistory));

            clearHistoryButton[0] += 7;
          // todo overflow
            if (clearHistoryButton[0] > 255) {
              clearHistoryButton[0] -= 255;
              clearHistoryButton[1] += 1;
            }
            //else {
              //;
            //}

            clearIterator++;
          }
          // todo xy overflow
          // Decrease scroll button size every 'n' 'scrollM'
          // Button height and y coordinate is based on number of calculations over the window
        // doesnt totally work unless convert to int and divide or use powers of two
        // maximum calculations: 51
////////////////
////////////////
          if (totalCalculations > visibleCalculations-2 && visibleCalculations != 0) {
            scrollButtonHeight = (historyWindow[18] / ( totalCalculations - (visibleCalculations-1)));
            scrollButtonPolyfill[12] = historyWindow[12] + historyWindow[16] - 10;
            scrollButtonPolyfill[13] = historyWindow[13];
            //printf("visibleCalculations %d  totalCalculations %d\n", visibleCalculations, totalCalculations);
            if (historyWindow[14] + ( scrollButtonHeight * scrollM ) > 255) {
              scrollButtonPolyfill[14] = (historyWindow[14] + ( scrollButtonHeight * scrollM )) - 255;
              scrollButtonPolyfill[15] = historyWindow[15] + 1;
            }
            else {
              scrollButtonPolyfill[14] = historyWindow[14] + ( scrollButtonHeight * scrollM );
              scrollButtonPolyfill[15] = historyWindow[15];
            }
            //printf("scrollM %d  div %d %d  window %d\n", scrollM, scrollButtonPolyfill[14], scrollButtonPolyfill[15], historyWindow[18]);
            // 'write()' the regular scroll button color.
            scrollButtonPolyfill[8] = gcID.one + gcIDSix;
            scrollButtonPolyfill[16] = 10;
            scrollButtonPolyfill[17] = 0;
            scrollButtonPolyfill[18] = scrollButtonHeight;
            scrollButtonPolyfill[19] = 0;
            scrollButtonPolyfillWrite = write(sock, scrollButtonPolyfill, sizeof(scrollButtonPolyfill));
          }
          // Initial 'y' coordinate. Incremented after every arithmatic in the loop.
          // Overflow for the initial y coordinate
          if ((historyWindow[14] + 20 ) > 255) {
            keyInputText[14] = ( historyWindow[14] + 20 ) - 255;
            keyInputText[15] = historyWindow[15] + 1 ;
          }
          else {
            keyInputText[14] = historyWindow[14] + 20;
            keyInputText[15] = historyWindow[15];
          }
          // 'm' and 'n' are responsible for tracking current length and increasing y coordinate.
          n = 1;
          // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
          //i = 0;
          // Decreasing space between characters.
          j = 10;
          // Equation is 'historyWindow' right x coordinate minus the length of the char spacing.
          k = (10 * keyInputAnswerLength[m]) + 25;
          // 'write()' the history input/output arithmatic 'charKeyInputAnswer[]' in the 'historyWindow'.
          while (i < charKeyInputAnswerLength) {
            // x coordinate plus 'historyWindow' width minus the current expression's length * 10, plus 'j' for character spacing.
            previousKeyInput12 = (historyWindow[12] + historyWindow[16] - k) + j;
            //previousKeyInput12 = historyWindow[12] + j;
            previousKeyInput13 = historyWindow[13] + historyWindow[17];

            // Overflow for the decreasing x coordinate.
            if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
              keyInputText[12] = previousKeyInput12 - 255;
              keyInputText[13] = previousKeyInput13 + 1;
            }
            else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
              keyInputText[12] = previousKeyInput12;
              keyInputText[13] = previousKeyInput13;
            }
            else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
              keyInputText[12] = previousKeyInput12 + 255;
              keyInputText[13] = previousKeyInput13 - 1;
            }
            else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
              keyInputText[12] = previousKeyInput12 + 510;
              keyInputText[13] = previousKeyInput13 - 2;
            }
            else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
              keyInputText[12] = previousKeyInput12 + 765;
              keyInputText[13] = previousKeyInput13 - 3;
            }
            else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
              keyInputText[12] = previousKeyInput12 + 1020;
              keyInputText[13] = previousKeyInput13 - 4;
            }
            else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
              keyInputText[12] = previousKeyInput12 + 1275;
              keyInputText[13] = previousKeyInput13 - 5;
            }
            else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
              keyInputText[12] = previousKeyInput12 + 1530;
              keyInputText[13] = previousKeyInput13 - 6;
            }
            else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
              keyInputText[12] = previousKeyInput12 + 1785;
              keyInputText[13] = previousKeyInput13 - 7;
            }
            else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
              keyInputText[12] = previousKeyInput12 + 2040;
              keyInputText[13] = previousKeyInput13 - 8;
            }
            else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
              keyInputText[12] = previousKeyInput12 + 2295;
              keyInputText[13] = previousKeyInput13 - 9;
            }
            // 'write()' if the text coordinate is greater than the left most text window boundary.
            // Left most text window boundary.
            if ( (keyInputText[13] > historyWindow[13]) || (keyInputText[13] == historyWindow[13] && keyInputText[12] >= historyWindow[12]) ) {
              //printf("text %d %d  x coord %d %d\n", keyInputText[14], keyInputText[15], (historyWindow[14] + historyWindow[18]) - 255, 1);
              //printf("y lim %d %d\n", historyWindow[14] + historyWindow[18] - 255, keyInputText[15]);
              //printf("2nd lim %d %d\n", ((historyWindow[14] + historyWindow[18]) - 20) - 255, keyInputText[15] );
              if ( (keyInputText[15] < 1) || (keyInputText[15] == 1 && keyInputText[14] <= ((historyWindow[14] + historyWindow[18]) - 255 - 20))) {
                // Vertical coordinate limit.
                // The text string.
                keyInputText[18] = charKeyInputAnswer[i];
                //printf("%d %c  x %d\n", i, charKeyInputAnswer[i]);
                keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
              }
            }
            else {
              //printf("  charSkip\n");
              // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
              //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
            //charSkip = 0;
            }
            // Increases the y coordinate when the current expression's length 'n' equals
            // that expression's length previously recorded on input with 'keyInputAnswerLength[m]'.
            // 'm' is increased and 'n' is reset as '0'. Space 'j' is also reset to '0'.
            //       m   0  1  2  3  4
            // '...l[m]' 5  7  6  ....
            //       n   5  7  6  ....
            if ( n == keyInputAnswerLength[m] ) {
              m++;
              // 'm' is ordered '1-n' height of the window. 'historyWindow' shifts text upward when
              // 'scrollM' is greater than 0 and the difference 'm - scrollM' retains the vertical spacing.
              if (scrollM > 0) {
                if ((historyWindow[14] + 20 + ((m - scrollM) * 20) ) > 255) {
                  keyInputText[14] = ( historyWindow[14] + 20 + ((m - scrollM) * 20) ) - 255;
                  keyInputText[15] = historyWindow[15] + 1 ;
                }
                else {
                  keyInputText[14] = historyWindow[14] + 20 + ((m - scrollM) * 20);
                  keyInputText[15] = historyWindow[15];
                }
              }
              else {
                if ((historyWindow[14] + 20 + (m * 20) ) > 255) {
                  keyInputText[14] = ( historyWindow[14] + 20 + (m * 20) ) - 255;
                  keyInputText[15] = historyWindow[15] + 1 ;
                }
                else {
                  keyInputText[14] = historyWindow[14] + 20 + (m * 20);
                  keyInputText[15] = historyWindow[15];
                }
              }
              // char spacing '10' * the length of the next expression.
              k = (10 * keyInputAnswerLength[m]) + 25;
              j = 0;
              n = 0;
            }
            // Length of the current arithmatic (starts at '1').
            n++;
            // Entire historical char[].
            i++;
            // Space incrementer.
            j = j + 10;
          }
          historyWindowBorder[12] = 0;
          historyWindowBorder[13] = 0;
          historyWindowBorder[14] = buttonBorder[8][14];
          historyWindowBorder[15] = buttonBorder[8][15];
          historyWindowBorder[16] = (buttonBorder[4][16] * 4) + 20 + 2;
          historyWindowBorder[17] = buttonBorder[4][17];
          historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 20 + 2;
          historyWindowBorder[19] = buttonBorder[4][19];
          historyWindowBorderWrite = write(sock, historyWindowBorder, sizeof(historyWindowBorder));
        }  // Closes the 'historyCheck == 0'
        j = 0;
*/

/*
        printf("    j %d  input:%c  charSkip: %d\n", j, keyInput, charSkip);

        // Removes one or all of the characters.
        //     Backspace      or      clear    'c'
        if (keyInput == 22 || keyInput == 99) {
          charSkip = 1;
        }
        // If the input text window is full, skip until 'Backspace' or 'c' clear.
        if (charSkip == 0) {
          continue;
        }
*/
      } // Closes 'eventCode == 5'

      else if (eventCode == 6) {
        // Mouse movement.

        //button = responseWindowInput[1];
        // '0' button mouse click.
        // printf("button = %d\n", button);
        //printf("mouseX = %d\n", mouseX);
        //printf("mouseY = %d\n", mouseY);

        // Number of buttons when screensize is 1.) or 0.)
        if (screenCheckOne == 1) {
          numberButtons = 41;
        }
        else if (screenCheckZero == 1) {
          numberButtons = 21;
        }
        // Longer explanation with visuals exists above when 'eventCode == 4'.

        // 'j' starts at '1' and is the same as the first packet loop used in the 'write()' step.
        // Buttons are ordered left to right 1-20 or 1-40 and 'j' is used to write the 'charKeyInput[intKeyInputIterator]' after
        // the correct button has been determined in the first 'while' loop.
        j = 1;
        k = 0;
        // The check values for the first button.
        x1LowCheck = 0;
        y1LowCheck = 0;
        x1HighCheck = 0;
        y1HighCheck = 0;
        x2LowCheck = 0;
        y2LowCheck = 0;
        x2HighCheck = 0;
        y2HighCheck = 0;
        while (j < numberButtons) {
          // The check values are reset to '0' each iteration.
          x1LowCheck = 0;
          y1LowCheck = 0;
          x1HighCheck = 0;
          y1HighCheck = 0;
          x2LowCheck = 0;
          y2LowCheck = 0;
          x2HighCheck = 0;
          y2HighCheck = 0;
          // 'k' is used in the high limit for x and y coordinates i.e. 'buttonBorderXXYY[k]', 'buttonBorderXXYY[k+1]', etc.
          k = (j - 1) * 4;
          //printf("j: %d  k: %d\n", j,k);
          //
          //printf("x1 buttonBorder[j][12]:  %d  x2 buttonBorder[j][13]:  %d\n", buttonBorder[j][12], buttonBorder[j][13]);
          //printf("y1 buttonBorder[j][14]:  %d  y2 buttonBorder[j][15]:  %d\n", buttonBorder[j][14], buttonBorder[j][15]);
          //printf("high x1 buttonBorderXXYY[k]:  %d  x2 buttonBorderXXYY[k+1]:  %d\n", buttonBorderXXYY[k], buttonBorderXXYY[k+1]);
          //printf("high y1 buttonBorderXXYY[k+2]:  %d  y2 buttonBorderXXYY[k+3]:  %d\n", buttonBorderXXYY[k+2], buttonBorderXXYY[k+3]);

          //printf("screenCheckOne: %d\n", screenCheckOne);
          //printf("screenCheckZero: %d\n", screenCheckZero);
          // Use the other two 'char[]' 'buttonBorderOne' and 'buttonBorderXXYYOne' since you cant resize regular arrays without using heap memory.
          if (screenCheckOne == 1) {
            // x2 low boundary
            if (responseWindowInput[25] >= buttonBorderOne[j][13]) {
              x2LowCheck = 1;
              // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
              // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
              // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
              // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
              // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
              if (responseWindowInput[25] == buttonBorderOne[j][13] && responseWindowInput[24] >= buttonBorderOne[j][12]) {
                x1LowCheck = 1;
              }
              else if (responseWindowInput[25] > buttonBorderOne[j][13]) {
                x1LowCheck = 1;
              }
            }
            // 'y2' low is identical to the above explanation.
            if (responseWindowInput[27] >= buttonBorderOne[j][15]) {
              y2LowCheck = 1;
              if (responseWindowInput[27] == buttonBorderOne[j][15] && responseWindowInput[26] >= buttonBorderOne[j][14]) {
                y1LowCheck = 1;
              }
              else if (responseWindowInput[27] > buttonBorderOne[j][15]) {
                y1LowCheck = 1;
              }
            }
            // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
            // x2 high
            if (responseWindowInput[25] <= buttonBorderXXYYOne[k+1]) {
              x2HighCheck = 1;
              if (responseWindowInput[25] == buttonBorderXXYYOne[k+1] && responseWindowInput[24] <= buttonBorderXXYYOne[k]) {
                x1HighCheck = 1;
              }
              else if (responseWindowInput[25] < buttonBorderXXYYOne[k+1]) {
                x1HighCheck = 1;
              }
            }
            // y2 high
            if (responseWindowInput[27] <= buttonBorderXXYYOne[k+3]) {
              y2HighCheck = 1;
              if (responseWindowInput[27] == buttonBorderXXYYOne[k+3] && responseWindowInput[26] <= buttonBorderXXYYOne[k+2]) {
                y1HighCheck = 1;
              }
              else if (responseWindowInput[27] < buttonBorderXXYYOne[k+3]) {
                y1HighCheck = 1;
              }
            }
          }
          // Use the other two 'char[]' 'buttonBorder' and 'buttonBorderXXYY'.
          else if (screenCheckZero == 1) {
            // x2 low boundary
            if (responseWindowInput[25] >= buttonBorder[j][13]) {
              x2LowCheck = 1;
              // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
              // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
              // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
              // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
              // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
              if (responseWindowInput[25] == buttonBorder[j][13] && responseWindowInput[24] >= buttonBorder[j][12]) {
                x1LowCheck = 1;
              }
              else if (responseWindowInput[25] > buttonBorder[j][13]) {
                x1LowCheck = 1;
              }
            }
            // 'y2' low is identical to the above explanation.
            if (responseWindowInput[27] >= buttonBorder[j][15]) {
              y2LowCheck = 1;
              if (responseWindowInput[27] == buttonBorder[j][15] && responseWindowInput[26] >= buttonBorder[j][14]) {
                y1LowCheck = 1;
              }
              else if (responseWindowInput[27] > buttonBorder[j][15]) {
                y1LowCheck = 1;
              }
            }
            // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
            // x2 high
            if (responseWindowInput[25] <= buttonBorderXXYY[k+1]) {
              x2HighCheck = 1;
              if (responseWindowInput[25] == buttonBorderXXYY[k+1] && responseWindowInput[24] <= buttonBorderXXYY[k]) {
                x1HighCheck = 1;
              }
              else if (responseWindowInput[25] < buttonBorderXXYY[k+1]) {
                x1HighCheck = 1;
              }
            }
            // Clicking the button returns '0-9' or the other calculator inputs.
            //
            // y2 high
            if (responseWindowInput[27] <= buttonBorderXXYY[k+3]) {
              y2HighCheck = 1;
              if (responseWindowInput[27] == buttonBorderXXYY[k+3] && responseWindowInput[26] <= buttonBorderXXYY[k+2]) {
                y1HighCheck = 1;
              }
              else if (responseWindowInput[27] < buttonBorderXXYY[k+3]) {
                y1HighCheck = 1;
              }
            }
          }
          //printf("x2LowCheck = %d  y2LowCheck = %d  x2HighCheck = %d  y2HighCheck = %d  ", x2LowCheck, y2LowCheck, x2HighCheck, y2HighCheck);
          //printf("x1LowCheck = %d  y1LowCheck = %d  x1HighCheck = %d  y1HighCheck = %d\n", x1LowCheck, y1LowCheck, x1HighCheck, y1HighCheck);
          // If all the checks are true, the appropriate button is used for input.
          if (x2LowCheck == 1) {
            if (y2LowCheck == 1) {
              if (x2HighCheck == 1) {
                if (y2HighCheck == 1) {
                  if (x1LowCheck == 1) {
                    if (y1LowCheck == 1) {
                      if (x1HighCheck == 1) {
                        if (y1HighCheck == 1) {
                          // 'j' is the order of the buttons from left to right.
                          //printf("button '  %d  '\n", j);
                          //printf("X1 responseWindowInput[24] = %d\n", responseWindowInput[24]);
                          //printf("X2 responseWindowInput[25] = %d\n", responseWindowInput[25]);
                          //printf("Y1 responseWindowInput[26] = %d\n", responseWindowInput[26]);
                          //printf("Y2 responseWindowInput[27] = %d\n", responseWindowInput[27]);
                          break;
                        }
                      }
                    }
                  }
                }
              }
            }
          }
          j++;
        }        // 'while'    end bracket for the XY coordinate check
        if (x2LowCheck == 0) {
          j = 0;
        }
        if (y2LowCheck == 0) {
          j = 0;
        }
        if (x2HighCheck == 0) {
          j = 0;
        }
        if (y2HighCheck == 0) {
          j = 0;
        }
        if (x1LowCheck == 0) {
          j = 0;
        }
        if (y1LowCheck == 0) {
          j = 0;
        }
        if (x1HighCheck == 0) {
          j = 0;
        }
        if (y1HighCheck == 0) {
          j = 0;
        }

        // These 'j' are not counted as a button if the historyWindow is out.
        if (historyCheck == 0) {
          if (j == 5 || j == 6 || j == 7) { // 8, 9, 10
            j = 0;
          }
          else if (j == 9 || j == 10 || j == 11) { // 4, 5, 6
            j = 0;
          }
          else if (j == 13 || j == 14 || j == 15) { // 1, 2, 3
            j = 0;
          }
        }




///////////////////////////




        // Check for history/keyboard button
        if (j == 0) {
          x1LowCheck = 0;
          y1LowCheck = 0;
          x1HighCheck = 0;
          y1HighCheck = 0;
          x2LowCheck = 0;
          y2LowCheck = 0;
          x2HighCheck = 0;
          y2HighCheck = 0;

          //printf("x %d %d y %d %d width %d %d height %d %d\n", historyButtonPolyfill[12], historyButtonPolyfill[13], historyButtonPolyfill[14], historyButtonPolyfill[15], historyButtonPolyfill[16], historyButtonPolyfill[17], historyButtonPolyfill[18], historyButtonPolyfill[19]);
          // x2 low boundary
          if (responseWindowInput[25] >= historyButtonPolyfill[13]) {
            x2LowCheck = 1;
            // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
            // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
            // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
            // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
            // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
            if (responseWindowInput[25] == historyButtonPolyfill[13] && responseWindowInput[24] >= historyButtonPolyfill[12]) {
              x1LowCheck = 1;
            }
            else if (responseWindowInput[25] > historyButtonPolyfill[13]) {
              x1LowCheck = 1;
            }
          }
          // 'y2' low is identical to the above explanation.
          if (responseWindowInput[27] >= historyButtonPolyfill[15]) {
            y2LowCheck = 1;
            if (responseWindowInput[27] == historyButtonPolyfill[15] && responseWindowInput[26] >= historyButtonPolyfill[14]) {
              y1LowCheck = 1;
            }
            else if (responseWindowInput[27] > historyButtonPolyfill[15]) {
              y1LowCheck = 1;
            }
          }


          // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
          // x2 high
          if (responseWindowInput[25] <= (historyButtonPolyfill[13] + historyButtonPolyfill[17]) ) {
            x2HighCheck = 1;
            if (responseWindowInput[25] == (historyButtonPolyfill[13] +historyButtonPolyfill[17]) && responseWindowInput[24] <= (historyButtonPolyfill[12] + historyButtonPolyfill[16]) ) {
              x1HighCheck = 1;
            }
            else if (responseWindowInput[25] < (historyButtonPolyfill[13] + historyButtonPolyfill[17]) ) {
              x1HighCheck = 1;
            }
          }
          // y2 high
          if (responseWindowInput[27] <= (historyButtonPolyfill[15] + historyButtonPolyfill[19]) ) {
            y2HighCheck = 1;
            if (responseWindowInput[27] == (historyButtonPolyfill[15] + historyButtonPolyfill[19]) && responseWindowInput[26] <= (historyButtonPolyfill[14] + historyButtonPolyfill[18]) ) {
              y1HighCheck = 1;
            }
            else if (responseWindowInput[27] < (historyButtonPolyfill[15] + historyButtonPolyfill[19]) ) {
              y1HighCheck = 1;
            }
          }

          // If all the checks are true, the appropriate button is used for input.
          if (x2LowCheck == 1) {
            if (y2LowCheck == 1) {
              if (x2HighCheck == 1) {
                if (y2HighCheck == 1) {
                  if (x1LowCheck == 1) {
                    if (y1LowCheck == 1) {
                      if (x1HighCheck == 1) {
                        if (y1HighCheck == 1) {
                          // 'j' is the history/keyboard button.
                          j = 42;
                          //printf("button '  %d  '\n", j);
                        }
                      }
                    }
                  }
                }
              }
            }
          }

          // 'j' is not a button.
          if (x2LowCheck == 0) {
            j = 0;
          }
          if (y2LowCheck == 0) {
            j = 0;
          }
          if (x2HighCheck == 0) {
            j = 0;
          }
          if (y2HighCheck == 0) {
            j = 0;
          }
          if (x1LowCheck == 0) {
            j = 0;
          }
          if (y1LowCheck == 0) {
            j = 0;
          }
          if (x1HighCheck == 0) {
            j = 0;
          }
          if (y1HighCheck == 0) {
            j = 0;
          }
        } // Closes 'if j == 0'  'j = 42;'

        // <- the character array from 'eventCode == 2' for keyboard input where the calculation is completed and written to the text window.
          // charKeyInput[intKeyInputIterator];

        // Use the button coordinates and dimensions to change the button color to 'gcID.one + gcIDSix' when hovered over.
        subsetButtonPolyfill[buttonElements];
        subsetButtonPolyfill[0] = 70;
        subsetButtonPolyfill[1] = 0;
        subsetButtonPolyfill[2] = 5;
        subsetButtonPolyfill[3] = 0;

        subsetButtonPolyfill[4] = windowID.one;
        subsetButtonPolyfill[5] = windowID.two;
        subsetButtonPolyfill[6] = windowID.three;
        subsetButtonPolyfill[7] = windowID.four;

        //                  [8]
        subsetButtonPolyfill[9] = gcID.two;
        subsetButtonPolyfill[10] = gcID.three;
        subsetButtonPolyfill[11] = gcID.four;

        //printf("j: %d\n", j);
        // Screen size 0.)
        if (screenCheckZero == 1) {
            // might switch these two around i.e.:
            // if (j == 0) {   ...reset the buttons to default color

          // Reset the buttons to the original when 'j' is not a button '0'.
          // This occurs when the mouse is moved off a button to '0' space.
          if (j == 0) {
            // Plus and minus 4 from the last pressed button 'secondPreviousJ'.
            // Resets 8 or 16 buttons instead of all 20 or 40. i.e. previous row and current row starting at the button.
            // Sometimes only one 'while(1)' iteration captures a non button hover '0' and less buttons need to
            // be reset, otherwise an excessive amount of buttons are highlighted before being reset to the original color.
            if (j == 0 && previousJ > 0) {
              subsetButtonPolyfill[8] = gcID.one + gcIDFour;
              k = previousJ - buttonColumns;
              // 'k' is '1' if the subtraction step is below '1'.
              if (k <= 0) {
                k = 1;
              }
              m = previousJ + buttonColumns;
              // 'm' is 'numberButtons' if the addition step is above the number of buttons.
              if (m > numberButtons) {
                m = numberButtons - 1;
              }
            }
            // Reset all 'numberButtons' (20 or 40) if the mouse hovers off the buttons for two iterations.
            else if (j == 0 && previousJ == 0) {
              subsetButtonPolyfill[8] = gcID.one + gcIDFour;
              k = 1;
              m = numberButtons - 1;
            }
            // Change the buttons (+-4 or all 20 or 40) back to the original color if the mouse hovers outside of the coordinates.
            while (k < (m + 1)) {
              subsetButtonPolyfill[12] = buttonPolyfill[k][12];
              subsetButtonPolyfill[13] = buttonPolyfill[k][13];
              subsetButtonPolyfill[14] = buttonPolyfill[k][14];
              subsetButtonPolyfill[15] = buttonPolyfill[k][15];
              subsetButtonPolyfill[16] = buttonPolyfill[k][16];
              subsetButtonPolyfill[17] = buttonPolyfill[k][17];
              subsetButtonPolyfill[18] = buttonPolyfill[k][18];
              subsetButtonPolyfill[19] = buttonPolyfill[k][19];

              subsetButtonBorder[12] = buttonPolyfill[k][12];
              subsetButtonBorder[13] = buttonPolyfill[k][13];
              subsetButtonBorder[14] = buttonPolyfill[k][14];
              subsetButtonBorder[15] = buttonPolyfill[k][15];
              subsetButtonBorder[16] = buttonPolyfill[k][16];
              subsetButtonBorder[17] = buttonPolyfill[k][17];
              subsetButtonBorder[18] = buttonPolyfill[k][18];
              subsetButtonBorder[19] = buttonPolyfill[k][19];

              if (historyCheck == 0) {
                // Skips the iteration if the historyWindow is out
                // 8, 9, 10 // 4, 5, 6 // 1, 2, 3
                if (k == 5 || k == 6 || k == 7 || k == 9 || k == 10 || k == 11 || k == 13 || k == 14 || k == 15) {
                  k++;
                  i++;
                  continue;
                }
              }
              buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
              borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
              // 'write()' text for buttons with multiple characters. <- change this when 'screenCheckOne == 1'.
              if (k == 1 || k == 2) {
                // Multiple characters for buttons 1 and 2 are written through resizing the x coordinate.
                buttonText12XStartCoordinate = 0;
                // The space between characters.
                buttonText12XIncrementor = 10; // 5
                charMultiButtonTextCheck = 0;
                // The first character's x coordinate based on the middle of the button 'buttonText[k][12]'.
                //                                    middle     +         i.e. -5
                //printf("  buttonText12XCountStart[k-1]  %d\n", buttonText12XCountStart[k-1]);
                buttonText12XStartCoordinate = buttonText[k][12] + buttonText12XCountStart[k-1];
                buttonText13XStartCoordinate = buttonText[k][13];
                if (buttonText12XStartCoordinate < 0) {
                  buttonText12XStartCoordinate = buttonText[k][12] + buttonText12XCountStart[k-1] + 255;
                  buttonText13XStartCoordinate = buttonText[k][13] - 1;
                }
                // Increments characters in 'charMultiButtonText'.
                if (k == 1) {
                  i = 0;
                }
                if (k == 2) {
                  i = 3;
                }

                while (i < sizeof(charMultiButtonText)) {
                  // Button characters > 1 from 'charMultiButtonText[k]' use the ' ' (ascii 32) space character as a
                  // seperator and the next button's first character is reset 'buttonText12XStartCoordinate'.
                  if (charMultiButtonText[i] == ' ') {
                    // Skips the ' ' space word delimiter.
                    i++;
                    break;
                  }
                  // X coordinate
                  if (buttonText12XStartCoordinate < 256) {
                    subsetButtonText[12] = buttonText12XStartCoordinate;
                    subsetButtonText[13] = buttonText13XStartCoordinate;
                  }
                  else if (buttonText12XStartCoordinate > 255 && buttonText12XStartCoordinate < 511) {
                    subsetButtonText[12] = buttonText12XStartCoordinate - 255;
                    subsetButtonText[13] = buttonText13XStartCoordinate + 1;
                  }
                  //printf("  %c[%d] %d %d\n", charMultiButtonText[j], j, subsetButtonText[12], subsetButtonText[13]);
                  // Y coordinate
                  subsetButtonText[14] = buttonText[k][14];
                  subsetButtonText[15] = buttonText[k][15];
                  // Incrementing character in 'charMultiButtonText' and 'write()' to the window.
                  subsetButtonText[18] = charMultiButtonText[i];
                  charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                  // Incrementing the low X coordinate with 'buttonText12XIncrementor'.
                  //                                     previous  middle     +     5
                  buttonText12XStartCoordinate = buttonText12XStartCoordinate + buttonText12XIncrementor; // 5
                  i++;
                } // closes multiple text while loop

              }
              else {
                subsetButtonText[12] = buttonText[k][12];
                subsetButtonText[13] = buttonText[k][13];
                subsetButtonText[14] = buttonText[k][14];
                subsetButtonText[15] = buttonText[k][15];
                subsetButtonText[16] = buttonText[k][16];
                subsetButtonText[17] = buttonText[k][17];
                subsetButtonText[18] = buttonText[k][18];
                subsetButtonText[19] = buttonText[k][19];
                buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
              }
              //printf("  k: %d\n", k);
              //printf("  m+1: %d\n", m+1);
              k++;
            } // closes the button background reset while loop
          }
          // Changes the background to indicate it is hovered over.
          if (j > 0) { // used to be j == previousJ
            subsetButtonPolyfill[8] = gcID.one + gcIDSix;
            subsetButtonPolyfill[12] = buttonPolyfill[j][12];
            subsetButtonPolyfill[13] = buttonPolyfill[j][13];
            subsetButtonPolyfill[14] = buttonPolyfill[j][14];
            subsetButtonPolyfill[15] = buttonPolyfill[j][15];
            subsetButtonPolyfill[16] = buttonPolyfill[j][16];
            subsetButtonPolyfill[17] = buttonPolyfill[j][17];
            subsetButtonPolyfill[18] = buttonPolyfill[j][18];
            subsetButtonPolyfill[19] = buttonPolyfill[j][19];

            subsetButtonBorder[12] = buttonPolyfill[j][12];
            subsetButtonBorder[13] = buttonPolyfill[j][13];
            subsetButtonBorder[14] = buttonPolyfill[j][14];
            subsetButtonBorder[15] = buttonPolyfill[j][15];
            subsetButtonBorder[16] = buttonPolyfill[j][16];
            subsetButtonBorder[17] = buttonPolyfill[j][17];
            subsetButtonBorder[18] = buttonPolyfill[j][18];
            subsetButtonBorder[19] = buttonPolyfill[j][19];

//////event Code 6
// screenSizeZero
// 0
            buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
            borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));

            // 'write()' text for buttons with multiple characters.
/////////////////////////////
/////////////////////////////
// doesn't write() sometimes
            if (j == 1 || j == 2) {
              // Multiple characters for buttons 1 and 2 are written through resizing the x coordinate.
              buttonText12XStartCoordinate = 0;
              // The space between characters.
              buttonText12XIncrementor = 10; // 5
              charMultiButtonTextCheck = 0;
              // The first character's x coordinate based on the middle of the button 'buttonText[k][12]'.
              //                                    middle     +         i.e. -5
              //printf("  buttonText12XCountStart[j-1]  %d\n", buttonText12XCountStart[j-1]);
              buttonText12XStartCoordinate = buttonText[j][12] + buttonText12XCountStart[j-1];
              buttonText13XStartCoordinate = buttonText[j][13];
              if (buttonText12XStartCoordinate < 0) {
                buttonText12XStartCoordinate = buttonText[j][12] + buttonText12XCountStart[j-1] + 255;
                buttonText13XStartCoordinate = buttonText[j][13] - 1;
              }
              // Increments characters in 'charMultiButtonText'.
              if (j == 1) {
                i = 0;
              }
              if (j == 2) {
                i = 3;
              }

              while (i < sizeof(charMultiButtonText)) {
                // Button characters > 1 from 'charMultiButtonText[k]' use the ' ' (ascii 32) space character as a
                // seperator and the next button's first character is reset 'buttonText12XStartCoordinate'.
                if (charMultiButtonText[i] == ' ') {
                  // Skips the ' ' space word delimiter.
                  i++;
                  break;
                }
                // X coordinate
                if (buttonText12XStartCoordinate < 256) {
                  subsetButtonText[12] = buttonText12XStartCoordinate;
                  subsetButtonText[13] = buttonText13XStartCoordinate;
                }
                else if (buttonText12XStartCoordinate > 255 && buttonText12XStartCoordinate < 511) {
                  subsetButtonText[12] = buttonText12XStartCoordinate - 255;
                  subsetButtonText[13] = buttonText13XStartCoordinate + 1;
                }
                //printf("  %c[%d] %d %d\n", charMultiButtonText[j], j, subsetButtonText[12], subsetButtonText[13]);
                // Y coordinate
                subsetButtonText[14] = buttonText[j][14];
                subsetButtonText[15] = buttonText[j][15];
                // Incrementing character in 'charMultiButtonText' and 'write()' to the window.
                subsetButtonText[18] = charMultiButtonText[i];
                charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                // Incrementing the low X coordinate with 'buttonText12XIncrementor'.
                //                                     previous  middle     +     5
                buttonText12XStartCoordinate = buttonText12XStartCoordinate + buttonText12XIncrementor; // 5
                i++;
              } // closes multiple text while loop
            }
            // Resets the non-multiple character buttons i.e. '4'.
            else {
              subsetButtonText[12] = buttonText[j][12];
              subsetButtonText[13] = buttonText[j][13];
              subsetButtonText[14] = buttonText[j][14];
              subsetButtonText[15] = buttonText[j][15];
              subsetButtonText[16] = buttonText[j][16];
              subsetButtonText[17] = buttonText[j][17];
              subsetButtonText[18] = buttonText[j][18];
              subsetButtonText[19] = buttonText[j][19];
              buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
            }
          }
        }

//////////////////
        // Screen size 1.)
        else if (screenCheckOne == 1) {
          // Reset the buttons to the original when 'j' is not a button '0'.
          // This occurs when the mouse is moved off a button to '0' space. Worst time complexity: '2 O(n)'.

          // Step 0       -> calculate starting button 'k' -> the button number 'j' minus 'buttonColumns' (8)
          //              -> calculate ending   button 'm' -> the button number 'j' plus  'buttonColumns' (8)
          // Step 1 j > 0 -> starting multiple char i
          //              -> ending   multiple char n
          //              -> change button background color darker, same border color, write button labels
          // Step 2 j = 0 & previousJ > 0   -> write +- 8 buttons       to the original color (saves time).
          // Step 3 j = 0 -> change all 40 button's background and text to the original color.


          // Step 0 - Calculates starting button 'k' and ending button 'm' using 'previousJ' +- 'buttonColumns (8).
          //          Button number 'j' is used to reset buttons to the hovered background color.
          if (j > 0) {
            k = j - buttonColumns;
            // 'k' is '1' if the subtraction step is below '1'.
            if (k <= 0) {
              k = 1;
            }
            m = j + buttonColumns;
            // 'm' is 'numberButtons' if the addition step is above the number of buttons.
            if (m > numberButtons) {
              m = numberButtons - 1;
            }
            //printf("j: %d  previousJ: %d  k: %d  m: %d\n", j, previousJ, k, m);
          }
          //   'previousJ' is used to reset +- 8 buttons to the original background color
          else if (j == 0 && previousJ > 0) {
            k = previousJ - buttonColumns;
            // 'k' is '1' if the subtraction step is below '1'.
            if (k <= 0) {
              k = 1;
            }
            m = previousJ + buttonColumns;
            // 'm' is 'numberButtons' if the addition step is above the number of buttons.
            if (m > numberButtons) {
              m = numberButtons - 1;
            }
            //printf("j: %d  previousJ: %d  k: %d  m: %d\n", j, previousJ, k, m);
          }
          // Otherwise reset all 40 buttons.
          else if (j == 0 && previousJ == 0) {
            k = 1;
            m = numberButtons - 1;
            //printf("j: %d  previousJ: %d  k: %d  m: %d\n", j, previousJ, k, m);
          }
          // Step 1 j > 0
          // Change hovered button background color darker, same border color, write button labels
          if (j > 0) {
            subsetButtonPolyfill[8] = gcID.one + gcIDSix;
            subsetButtonPolyfill[12] = buttonPolyfillOne[j][12];
            subsetButtonPolyfill[13] = buttonPolyfillOne[j][13];
            subsetButtonPolyfill[14] = buttonPolyfillOne[j][14];
            subsetButtonPolyfill[15] = buttonPolyfillOne[j][15];
            subsetButtonPolyfill[16] = buttonPolyfillOne[j][16];
            subsetButtonPolyfill[17] = buttonPolyfillOne[j][17];
            subsetButtonPolyfill[18] = buttonPolyfillOne[j][18];
            subsetButtonPolyfill[19] = buttonPolyfillOne[j][19];

            subsetButtonBorder[12] = buttonPolyfillOne[j][12];
            subsetButtonBorder[13] = buttonPolyfillOne[j][13];
            subsetButtonBorder[14] = buttonPolyfillOne[j][14];
            subsetButtonBorder[15] = buttonPolyfillOne[j][15];
            subsetButtonBorder[16] = buttonPolyfillOne[j][16];
            subsetButtonBorder[17] = buttonPolyfillOne[j][17];
            subsetButtonBorder[18] = buttonPolyfillOne[j][18];
            subsetButtonBorder[19] = buttonPolyfillOne[j][19];

            buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
            borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
            // 'write()' the text if the button has multiple characters.
            // 'ii' iterates the buttons and starts at '1' like 'j', 'k', and the button char[].
            ii = 1;
            // 'iii' is a check to not repeat setting the first char 'i'.
            iii = 0;
            // Start of the character list uses button count 'm' to stop.
            i = 0;
            // End of the character list uses button count 'm' to stop.
            n = 0;
            // Multiple character word length.
            buttonText12XCountStartIterator = 1;
            // Find the length of button 'j' word and the first coordinate.
            while (charMultiButtonTextOne[n] != '\0') {
              //printf("charMultiButtonTextOne[%d] %c\n", n, charMultiButtonTextOne[n]);
              // 'ii' is the button iterator and 'j' is the button that is hovered.
              if (ii == j) {
                // If the first letter 'i' hasn't been determined.
                if (iii == 0) {
                  // Single character buttons are 'n', multiple character buttons are 'n+1'.
                  if (charMultiButtonTextOne[n] == ' ' && charMultiButtonTextOne[n-1] == ' ') {
                    i = n;
                  }
                  // First button doesn't have ' ' before.
                  else if (j == 1 || j == 9 || j == 17 || j == 25 || j == 32) {
                    i = n;
                  }
                  else {
                    i = n+1;
                  }
                  iii = 1;
                }
                // Halt the loop.
                if (charMultiButtonTextOne[n+1] == ' ') {
                  break;
                }
                // Word length.
                if (iii == 1 && charMultiButtonTextOne[n] != ' ') {
                  buttonText12XCountStartIterator++;
                }
              }
              // Counts the multiple character buttons.
              if (charMultiButtonTextOne[n] != ' ') {
                // 'ii' is the button count.
                if (charMultiButtonTextOne[n+1] == ' ') {
                  //printf("ii %d\n", ii);
                  ii++;
                }
              }
              // Counts the single character buttons.
              else if (charMultiButtonTextOne[n-1] == ' ' && charMultiButtonTextOne[n] == ' ') {
                //printf("ii %d\n", ii);
                ii++;
              }
              n++;
            }
            //printf("\n");
            // Determine the hovered button 'j' first coordinate offset.
            if (buttonText12XCountStartIterator == 4) {                         // 4 char   previousCoordinateIterator
              buttonTextOne12XStartCoordinate = buttonTextOne[j][12] + buttonText12XCountStart[2]; // -15
            }
            else if (buttonText12XCountStartIterator == 3) {                    // 3 char
              buttonTextOne12XStartCoordinate = buttonTextOne[j][12] + buttonText12XCountStart[1]; // -10
            }
            else if (buttonText12XCountStartIterator == 2) {                    // 2 char
              buttonTextOne12XStartCoordinate = buttonTextOne[j][12] + buttonText12XCountStart[0]; // -5
            }
            // 'write()' the hovered 'charMultiButtonTextOne'.
            //printf("button j %d len %d  n %d\n", j, buttonText12XCountStartIterator, n);          // todo single character buttons.
            // Button's text length is not '1'.
            if (buttonText12XCountStartIterator > 1) {
              while (i <= n) {
                // 'n' starting coordinate.
                // 'buttonTextOne12XIncrementor' increased low X coordiante over '255'
                if (buttonTextOne12XStartCoordinate > 255) {
                  subsetButtonText[12] = buttonTextOne12XStartCoordinate - 255;
                  subsetButtonText[13] = buttonTextOne[j][13] + 1;
                }
                else {
                  subsetButtonText[12] = buttonTextOne12XStartCoordinate;
                  subsetButtonText[13] = buttonTextOne[j][13];
                }
                //printf("charMultiButtonTextOne[%d] %c low coord %d hi coord %d\n", i, charMultiButtonTextOne[i], buttonTextOne12XStartCoordinate, buttonTextOne[j][13]);
                //printf("  char len %d\n", buttonText12XCountStartIterator);
                subsetButtonText[12] = buttonTextOne12XStartCoordinate;
                subsetButtonText[13] = buttonTextOne[j][13];
                subsetButtonText[14] = buttonTextOne[j][14];
                subsetButtonText[15] = buttonTextOne[j][15]; // current text 'n' - length 'previousCoordinateIterator'.
                subsetButtonText[18] = charMultiButtonTextOne[i];
                charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                // Increment the character       'buttonTextOne12XStartCoordinate'+ 10
                buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + buttonTextOne12XIncrementor;
                i++;
              } // Closes multiple text button 'write()'
            }
            // Button's length is '1'.
            else {
              //printf("  j[%d] %c\n", j, charButtonTextOne[j]);
              subsetButtonText[12] = buttonTextOne[j][12];
              subsetButtonText[13] = buttonTextOne[j][13];
              subsetButtonText[14] = buttonTextOne[j][14];
              subsetButtonText[15] = buttonTextOne[j][15];
              subsetButtonText[18] = charButtonTextOne[j-1];  //
              charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
            }
          } // Closes the 'j > 0' conditional.
          // Reset the +-8 buttons to the original color.
          else if (j == 0 && previousJ > 0) { // || j == 0 && previousJ == 0
              // Step 2
              // Order of appearance: 2.0  2.5  2.2  2.4  2.3  2.1
              // Step 2.0
              // End of the multiple character loop when 'ii' equals 'm' or the end of the 'charMultiButtonTextOne[]'.
              // Step 2.1
              // Counts the multiple char buttons and single char buttons.
              // Step 2.2 (Appears first but the conditional is met after 'Step 2.1').
              // Uses the starting button 'k'. 'iii' is a check that indicates 'i' has been set.
              // Starting char 'i' based on incrementing char 'n' when incrementing button 'ii' = starting button 'k'.
              // Step 2.3
              // Length of the button word and first char 'write()'.
                // todo remove the first button since that button 'k-8' doesn't have a length.
              // Step 2.4
              // 'write()' characters from 'charMultiButtonTextOne[n]' '.1,2,...n' and skip the '0' char since it's written in 'Step 2.2'.
              // todo Step 2.5 <- doesnt make sense since this loop is to reduce lage time between 'write()' the entire 40 buttons.
              // Remove the conditional to 'write()' the darker button background color with a single loop.
              //
            // 'j' is the hovered button, 'k' is the first button 'j' - 8, and 'm' is the end button 'j' + 8 (numberColumns).
            // Worst case time complexity is 0(n) the size of the multiple text buttons.
            // 'ii' iterates the buttons and starts at '1' like 'j', 'k', and the button char[].
            ii = 1;
            // Start of the character list uses button count 'm' to stop.
            i = 0;
            // End of the character list uses button count 'm' to stop.
            n = 0;
            // 'iii' is used to check if the starting button 'i' has been set.
            iii = 0;
            // 'iv' used to check if the first char has been 'write()'.
            iv = 0;
            // Length of the word.
            buttonText12XCountStartIterator = 1;
            previousCoordinateIterator = 0;
            subsetButtonPolyfill[8] = gcID.one + gcIDFour;
            // 'charMultiButtonTextOne[n]' has a space delimiter ' ' and a space ' ' for each single char button until the next multiple text button.
              // skips the last 12 buttons
            while (charMultiButtonTextOne[n] != '\0') {
              // Step 2.0
              // End of the multiple character loop when 'ii' equals 'm+1' or the end of the 'char[]'.
              //printf("ii %d m %d     iv %d\n", ii, m, iv);
              if ((ii == m+2) || (n == (sizeof(charMultiButtonTextOne) - 1))) {
                n++;
                break;
              }
              // Step 2.2 (After 'Step 0' below).
              // For the starting button 'k'.
              // Starting char 'i' based on incrementing char 'n' when incrementing button 'ii' = starting button 'k'.
              if (ii == k && iii == 0) {
                // Single character buttons are 'n', multiple character buttons are 'n-1'.
                if (charMultiButtonTextOne[n] == ' ' && charMultiButtonTextOne[n-1] == ' ') {
                  i = n;
                }
                // First button doesn't have any spaces before. Button words after single character are also 'n'.
                else if (ii == 1 || ii == 9 || ii == 17 || ii == 25 || ii == 32) {
                  i = n;
                }
                else { // charMultiButtonTextOne[n] != ' '
                  i = n+1;
                }
                // 'iii' is a check that indicates 'i' has been set.
                iii = 1;
              }
              // Step 2.4
              // 'write()' characters from 'charMultiButtonTextOne[n]' '.1,2,...n' and skip the '0' char since it's written in 'Step 2.3'.
              if (iv == 1) {
                // Current button 'ii' - 8 'k' text first letter 'n' minus the word length 'previousCoordinateIterator'.
                if (k == 1 || k == 9 || k == 17 || k == 25 || k == 32) {
                  nn = (n+1) - previousCoordinateIterator;
                }
                else {
                  nn = n+1 - previousCoordinateIterator;
                }
                // Character 'nn' is not a space'.
                if (charMultiButtonTextOne[nn] != ' ') {
                    ///////// would not work if 4 word -> 2 word.
                  // Overflow coordinates.
                  if (buttonTextOne12XStartCoordinate > 255) {
                    subsetButtonText[12] = buttonTextOne12XStartCoordinate - 255;
                    subsetButtonText[13] = buttonTextOne[ii-1][13] + 1;
                  }
                  else {
                    subsetButtonText[12] = buttonTextOne12XStartCoordinate;
                    subsetButtonText[13] = buttonTextOne[ii-1][13];
                  }
                  subsetButtonText[14] = buttonTextOne[ii-1][14];
                  subsetButtonText[15] = buttonTextOne[ii-1][15];
                  //printf("char[%d] n-iter %d  %c\n", i, nn, charMultiButtonTextOne[nn]);
                  subsetButtonText[18] = charMultiButtonTextOne[nn];
                  charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                  //printf("  ii-1 %d nn %d len %d, char %c, 1stLowCoord %d hiCoord %d\n", ii-1, nn, previousCoordinateIterator, charMultiButtonTextOne[nn], subsetButtonText[12], subsetButtonText[13]);
                  //printf("         inner buttons previous  1stLowCoord %d hiCoord %d\n", buttonTextOne[ii-1][12], buttonTextOne[ii-1][13]);
                  // Increment the character 'buttonTextOne12XStartCoordinate'+ 10
                  buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + buttonTextOne12XIncrementor;
                }
                if (charMultiButtonTextOne[nn] == ' ') {
                  iv = 0;
                }

              }
              // Step 2.3
              // Length of the button word and first char 'write()'.
                // todo without the first button.
                // todo first row > 1 is -10 for each word
              if (iii == 1 && charMultiButtonTextOne[n] != ' ') {
                // Halts 'buttonText12XCountStartIterator' from iterating.
                // 'ii != m+1' prevents new button char 'write()'.
                // The 'break' at the start of the loop when 'ii == m+2' allows 'm' button text
                // to finish 'write()' when 'm+1' since the starting coordinate requires
                // word length from this conditional but would over'write()' the next button without 'ii != m+1'.
                if (charMultiButtonTextOne[n+1] == ' ' && iv == 0 && ii != m+1) {
                  // Changes the button fill to the original color.
                  //subsetButtonPolyfill[8] = gcID.one + gcIDFour;
                  subsetButtonPolyfill[12] = buttonPolyfillOne[ii][12];
                  subsetButtonPolyfill[13] = buttonPolyfillOne[ii][13];
                  subsetButtonPolyfill[14] = buttonPolyfillOne[ii][14];
                  subsetButtonPolyfill[15] = buttonPolyfillOne[ii][15];
                  subsetButtonPolyfill[16] = buttonPolyfillOne[ii][16];
                  subsetButtonPolyfill[17] = buttonPolyfillOne[ii][17];
                  subsetButtonPolyfill[18] = buttonPolyfillOne[ii][18];
                  subsetButtonPolyfill[19] = buttonPolyfillOne[ii][19];

                  subsetButtonBorder[12] = buttonPolyfillOne[ii][12];
                  subsetButtonBorder[13] = buttonPolyfillOne[ii][13];
                  subsetButtonBorder[14] = buttonPolyfillOne[ii][14];
                  subsetButtonBorder[15] = buttonPolyfillOne[ii][15];
                  subsetButtonBorder[16] = buttonPolyfillOne[ii][16];
                  subsetButtonBorder[17] = buttonPolyfillOne[ii][17];
                  subsetButtonBorder[18] = buttonPolyfillOne[ii][18];
                  subsetButtonBorder[19] = buttonPolyfillOne[ii][19];

// screenSizeOne eventCode 6
// 1 - changes button color back

                  buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
                  borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
                  // Determine the button 'ii' first coordinate offset.
                  // 'ii' is increased after this conditional in 'Step 0' thereforthly the 'write()' is '[ii-1]'.
                  if (buttonText12XCountStartIterator == 4) {                         // 4 char   previousCoordinateIterator
                    buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[2]; // -15
                  }
                  else if (buttonText12XCountStartIterator == 3) {                    // 3 char
                    buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[1]; // -10
                  }
                  else if (buttonText12XCountStartIterator == 2) {                    // 2 char
                    buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[0]; // -5
                  }
                  // 'write()' the first 'charMultiButtonTextOne'.
                  // 'n' starting coordinate.
                  // 'buttonTextOne12XIncrementor' increased low X coordiante over '255'
                  if (buttonTextOne12XStartCoordinate > 255) {
                    subsetButtonText[12] = buttonTextOne12XStartCoordinate - 255;
                    subsetButtonText[13] = buttonTextOne[ii][13] + 1;
                  }
                  else {
                    subsetButtonText[12] = buttonTextOne12XStartCoordinate;
                    subsetButtonText[13] = buttonTextOne[ii][13];
                  }
                  //printf("ii %d len %d 1stLowCoord %d hiCoord %d\n", ii, buttonText12XCountStartIterator, buttonTextOne12XStartCoordinate, buttonTextOne[ii][13]);
                  subsetButtonText[14] = buttonTextOne[ii][14];
                  subsetButtonText[15] = buttonTextOne[ii][15];
                  // Current button 'ii' - 8 'k' text first letter 'n' minus the word length 'buttonText12XCountStartIterator'.
                  if (k == 1 || k == 9 || k == 17 || k == 25 || k == 32) {
                    nn = (n+1) - buttonText12XCountStartIterator;
                  }
                  else {
                    nn = (n+1) - buttonText12XCountStartIterator;
                  }
                  //printf("char[%d] n-iter %d  %c\n", i, nn, charMultiButtonTextOne[nn]);
                  subsetButtonText[18] = charMultiButtonTextOne[nn];
                  charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                  //printf("ii %d nn %d len %d, char %c, 1stLowCoord %d hiCoord %d\n", ii, nn, buttonText12XCountStartIterator, charMultiButtonTextOne[nn], subsetButtonText[12], subsetButtonText[13]);
                  // Increment the first character 'buttonTextOne12XStartCoordinate'+ 10
                  buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + buttonTextOne12XIncrementor;

                  // 'iv' is used to check if the first 'charMultiButtonTextOne[n]' is 'write()'.
                  iv = 1;

                  // Reuse 'buttonText12XCountStartIterator' since the button count 'ii' is iterated after this conditional.
                  previousCoordinateIterator = buttonText12XCountStartIterator;
                  // Reset buttonText12XCountStartIterator
                  buttonText12XCountStartIterator = 0;
                }
                // Word length iterator.
                buttonText12XCountStartIterator++;
              }
              //printf("button %d strt %d    strt chr[%d] %c char[%d] %c", ii, k, i, charMultiButtonTextOne[i], n, charMultiButtonTextOne[n]);
              // Step 2.1
              // Counts the multiple char buttons.
              if (charMultiButtonTextOne[n] != ' ') {
                // 'ii' is the button count.
                if (charMultiButtonTextOne[n+1] == ' ') {
                  ii++;
                }
              }
              // Counts the single char buttons.
              else if (charMultiButtonTextOne[n-1] == ' ' && charMultiButtonTextOne[n] == ' ') {
                //subsetButtonPolyfill[8] = gcID.one + gcIDFour;
                subsetButtonPolyfill[12] = buttonPolyfillOne[ii][12];
                subsetButtonPolyfill[13] = buttonPolyfillOne[ii][13];
                subsetButtonPolyfill[14] = buttonPolyfillOne[ii][14];
                subsetButtonPolyfill[15] = buttonPolyfillOne[ii][15];
                subsetButtonPolyfill[16] = buttonPolyfillOne[ii][16];
                subsetButtonPolyfill[17] = buttonPolyfillOne[ii][17];
                subsetButtonPolyfill[18] = buttonPolyfillOne[ii][18];
                subsetButtonPolyfill[19] = buttonPolyfillOne[ii][19];

                subsetButtonBorder[12] = buttonPolyfillOne[ii][12];
                subsetButtonBorder[13] = buttonPolyfillOne[ii][13];
                subsetButtonBorder[14] = buttonPolyfillOne[ii][14];
                subsetButtonBorder[15] = buttonPolyfillOne[ii][15];
                subsetButtonBorder[16] = buttonPolyfillOne[ii][16];
                subsetButtonBorder[17] = buttonPolyfillOne[ii][17];
                subsetButtonBorder[18] = buttonPolyfillOne[ii][18];
                subsetButtonBorder[19] = buttonPolyfillOne[ii][19];

// 2
                buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
                borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
                // 'write()' the single characters.
                subsetButtonText[12] = buttonTextOne[ii][12];
                subsetButtonText[13] = buttonTextOne[ii][13];
                subsetButtonText[14] = buttonTextOne[ii][14];
                subsetButtonText[15] = buttonTextOne[ii][15];
                subsetButtonText[16] = buttonTextOne[ii][16];
                subsetButtonText[17] = buttonTextOne[ii][17];
                subsetButtonText[18] = buttonTextOne[ii][18];
                subsetButtonText[19] = buttonTextOne[ii][19];
                buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                ii++;
              }
              n++;
            } // Closes the 'charMultiButtonTextOne[n]' loop.

          } // Closes 'Step 2' 'j == 0 && previousJ > 0' conditional.
          // Step 3
          // Reset all buttons to the original color and text.
          else if (j == 0 && previousJ == 0) {
            // 'j' is the hovered button, 'k' is the first button 'j' - 8, and 'm' is the end button 'j' + 8 (numberColumns).
            // Worst case time complexity is 0(n) the size of the multiple text buttons.
            // 'ii' iterates the buttons and starts at '1' like 'j', 'k', and the button char[].
            ii = 1;
            // Start of the character list uses button count 'm' to stop.
            i = 0;
            // End of the character list uses button count 'm' to stop.
            n = 0;
            // 'iii' is used to check if the starting button 'i' has been set.
            iii = 0;
            // 'iv' used to check if the first char has been 'write()'.
            iv = 0;
            //k = 1;
            //m = numberButtons;
            // Length of the word.
            buttonText12XCountStartIterator = 1;
            previousCoordinateIterator = 0;
            subsetButtonPolyfill[8] = gcID.one + gcIDFour;
            // 'charMultiButtonTextOne[n]' has a space delimiter ' ' and a space ' ' for each single char button until the next multiple text button.
              // skips the last 12 buttons
            while (charMultiButtonTextOne[n] != '\0') {
              // Step 2.0
              // End of the multiple character loop when 'ii' equals 'm+1' or the end of the 'char[]'.
              //printf("ii %d m %d     iv %d\n", ii, m, iv);
              if ((ii == m+2) || (n == (sizeof(charMultiButtonTextOne) - 1))) {
                n++;
                break;
              }
              // Step 2.2 (After 'Step 0' below).
              // For the starting button 'k'.
              // Starting char 'i' based on incrementing char 'n' when incrementing button 'ii' = starting button 'k'.
              if (ii == k && iii == 0) {
                // Single character buttons are 'n', multiple character buttons are 'n-1'.
                if (charMultiButtonTextOne[n] == ' ' && charMultiButtonTextOne[n-1] == ' ') {
                  i = n;
                }
                // First button doesn't have any spaces before. Button words after single character are also 'n'.
                else if (ii == 1 || ii == 9 || ii == 17 || ii == 25 || ii == 32) {
                  i = n;
                }
                else { // charMultiButtonTextOne[n] != ' '
                  i = n+1;
                }
                // 'iii' is a check that indicates 'i' has been set.
                iii = 1;
              }
              // Step 2.4
              // 'write()' characters from 'charMultiButtonTextOne[n]' '.1,2,...n' and skip the '0' char since it's written in 'Step 2.3'.
              if (iv == 1) {
                // Current button 'ii' - 8 'k' text first letter 'n' minus the word length 'previousCoordinateIterator'.
                if (k == 1 || k == 9 || k == 17 || k == 25 || k == 32) {
                  nn = (n+1) - previousCoordinateIterator;
                }
                else {
                  nn = n+1 - previousCoordinateIterator;
                }
                // Character 'nn' is not a space'.
                if (charMultiButtonTextOne[nn] != ' ') {
                    ///////// would not work if 4 word -> 2 word.
                  // Overflow coordinates.
                  if (buttonTextOne12XStartCoordinate > 255) {
                    subsetButtonText[12] = buttonTextOne12XStartCoordinate - 255;
                    subsetButtonText[13] = buttonTextOne[ii-1][13] + 1;
                  }
                  else {
                    subsetButtonText[12] = buttonTextOne12XStartCoordinate;
                    subsetButtonText[13] = buttonTextOne[ii-1][13];
                  }
                  subsetButtonText[14] = buttonTextOne[ii-1][14];
                  subsetButtonText[15] = buttonTextOne[ii-1][15];
                  //printf("char[%d] n-iter %d  %c\n", i, nn, charMultiButtonTextOne[nn]);
                  subsetButtonText[18] = charMultiButtonTextOne[nn];
                  charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                  //printf("  ii-1 %d nn %d len %d, char %c, 1stLowCoord %d hiCoord %d\n", ii-1, nn, previousCoordinateIterator, charMultiButtonTextOne[nn], subsetButtonText[12], subsetButtonText[13]);
                  //printf("         inner buttons previous  1stLowCoord %d hiCoord %d\n", buttonTextOne[ii-1][12], buttonTextOne[ii-1][13]);
                  // Increment the character 'buttonTextOne12XStartCoordinate'+ 10
                  buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + buttonTextOne12XIncrementor;
                }
                if (charMultiButtonTextOne[nn] == ' ') {
                  iv = 0;
                }

              }
              // Step 2.3
              // Length of the button word and first char 'write()'.
                // todo without the first button.
                // todo first row > 1 is -10 for each word
              if (iii == 1 && charMultiButtonTextOne[n] != ' ') {
                // Halts 'buttonText12XCountStartIterator' from iterating.
                // 'ii != m+1' prevents new button char 'write()'.
                // The 'break' at the start of the loop when 'ii == m+2' allows 'm' button text
                // to finish 'write()' when 'm+1' since the starting coordinate requires
                // word length from this conditional but would over'write()' the next button without 'ii != m+1'.
                if (charMultiButtonTextOne[n+1] == ' ' && iv == 0 && ii != m+1) {
                  // Changes the button fill to the original color.
                  //subsetButtonPolyfill[8] = gcID.one + gcIDFour;
                  subsetButtonPolyfill[12] = buttonPolyfillOne[ii][12];
                  subsetButtonPolyfill[13] = buttonPolyfillOne[ii][13];
                  subsetButtonPolyfill[14] = buttonPolyfillOne[ii][14];
                  subsetButtonPolyfill[15] = buttonPolyfillOne[ii][15];
                  subsetButtonPolyfill[16] = buttonPolyfillOne[ii][16];
                  subsetButtonPolyfill[17] = buttonPolyfillOne[ii][17];
                  subsetButtonPolyfill[18] = buttonPolyfillOne[ii][18];
                  subsetButtonPolyfill[19] = buttonPolyfillOne[ii][19];

                  subsetButtonBorder[12] = buttonPolyfillOne[ii][12];
                  subsetButtonBorder[13] = buttonPolyfillOne[ii][13];
                  subsetButtonBorder[14] = buttonPolyfillOne[ii][14];
                  subsetButtonBorder[15] = buttonPolyfillOne[ii][15];
                  subsetButtonBorder[16] = buttonPolyfillOne[ii][16];
                  subsetButtonBorder[17] = buttonPolyfillOne[ii][17];
                  subsetButtonBorder[18] = buttonPolyfillOne[ii][18];
                  subsetButtonBorder[19] = buttonPolyfillOne[ii][19];
// 3
                  buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
                  borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
                  // Determine the button 'ii' first coordinate offset.
                  // 'ii' is increased after this conditional in 'Step 0' thereforthly the 'write()' is '[ii-1]'.
                  if (buttonText12XCountStartIterator == 4) {                         // 4 char   previousCoordinateIterator
                    buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[2]; // -15
                  }
                  else if (buttonText12XCountStartIterator == 3) {                    // 3 char
                    buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[1]; // -10
                  }
                  else if (buttonText12XCountStartIterator == 2) {                    // 2 char
                    buttonTextOne12XStartCoordinate = buttonTextOne[ii][12] + buttonText12XCountStart[0]; // -5
                  }
                  // 'write()' the first 'charMultiButtonTextOne'.
                  // 'n' starting coordinate.
                  // 'buttonTextOne12XIncrementor' increased low X coordiante over '255'
                  if (buttonTextOne12XStartCoordinate > 255) {
                    subsetButtonText[12] = buttonTextOne12XStartCoordinate - 255;
                    subsetButtonText[13] = buttonTextOne[ii][13] + 1;
                  }
                  else {
                    subsetButtonText[12] = buttonTextOne12XStartCoordinate;
                    subsetButtonText[13] = buttonTextOne[ii][13];
                  }
                  //printf("ii %d len %d 1stLowCoord %d hiCoord %d\n", ii, buttonText12XCountStartIterator, buttonTextOne12XStartCoordinate, buttonTextOne[ii][13]);
                  subsetButtonText[14] = buttonTextOne[ii][14];
                  subsetButtonText[15] = buttonTextOne[ii][15];
                  // Current button 'ii' - 8 'k' text first letter 'n' minus the word length 'buttonText12XCountStartIterator'.
                  if (k == 1 || k == 9 || k == 17 || k == 25 || k == 32) {
                    nn = (n+1) - buttonText12XCountStartIterator;
                  }
                  else {
                    nn = (n+1) - buttonText12XCountStartIterator;
                  }
                  //printf("char[%d] n-iter %d  %c\n", i, nn, charMultiButtonTextOne[nn]);
                  subsetButtonText[18] = charMultiButtonTextOne[nn];
                  charMultiButtonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                  //printf("ii %d nn %d len %d, char %c, 1stLowCoord %d hiCoord %d\n", ii, nn, buttonText12XCountStartIterator, charMultiButtonTextOne[nn], subsetButtonText[12], subsetButtonText[13]);
                  // Increment the first character 'buttonTextOne12XStartCoordinate'+ 10
                  buttonTextOne12XStartCoordinate = buttonTextOne12XStartCoordinate + buttonTextOne12XIncrementor;

                  // 'iv' is used to check if the first 'charMultiButtonTextOne[n]' is 'write()'.
                  iv = 1;

                  // Reuse 'buttonText12XCountStartIterator' since the button count 'ii' is iterated after this conditional.
                  previousCoordinateIterator = buttonText12XCountStartIterator;
                  // Reset buttonText12XCountStartIterator
                  buttonText12XCountStartIterator = 0;
                }
                // Word length iterator.
                buttonText12XCountStartIterator++;
              }
              //printf("button %d strt %d    strt chr[%d] %c char[%d] %c", ii, k, i, charMultiButtonTextOne[i], n, charMultiButtonTextOne[n]);
              // Step 2.1
              // Counts the multiple char buttons.
              if (charMultiButtonTextOne[n] != ' ') {
                // 'ii' is the button count.
                if (charMultiButtonTextOne[n+1] == ' ') {
                  ii++;
                }
              }
              // Counts the single char buttons.
              else if (charMultiButtonTextOne[n-1] == ' ' && charMultiButtonTextOne[n] == ' ') {
                //subsetButtonPolyfill[8] = gcID.one + gcIDFour;
                subsetButtonPolyfill[12] = buttonPolyfillOne[ii][12];
                subsetButtonPolyfill[13] = buttonPolyfillOne[ii][13];
                subsetButtonPolyfill[14] = buttonPolyfillOne[ii][14];
                subsetButtonPolyfill[15] = buttonPolyfillOne[ii][15];
                subsetButtonPolyfill[16] = buttonPolyfillOne[ii][16];
                subsetButtonPolyfill[17] = buttonPolyfillOne[ii][17];
                subsetButtonPolyfill[18] = buttonPolyfillOne[ii][18];
                subsetButtonPolyfill[19] = buttonPolyfillOne[ii][19];

                subsetButtonBorder[12] = buttonPolyfillOne[ii][12];
                subsetButtonBorder[13] = buttonPolyfillOne[ii][13];
                subsetButtonBorder[14] = buttonPolyfillOne[ii][14];
                subsetButtonBorder[15] = buttonPolyfillOne[ii][15];
                subsetButtonBorder[16] = buttonPolyfillOne[ii][16];
                subsetButtonBorder[17] = buttonPolyfillOne[ii][17];
                subsetButtonBorder[18] = buttonPolyfillOne[ii][18];
                subsetButtonBorder[19] = buttonPolyfillOne[ii][19];

// 4
                buttonPolyfillWrite = write(sock, subsetButtonPolyfill, sizeof(subsetButtonPolyfill));
                borderRectangleWrite = write(sock, subsetButtonBorder, sizeof(subsetButtonBorder));
                // 'write()' the single characters.
                subsetButtonText[12] = buttonTextOne[ii][12];
                subsetButtonText[13] = buttonTextOne[ii][13];
                subsetButtonText[14] = buttonTextOne[ii][14];
                subsetButtonText[15] = buttonTextOne[ii][15];
                subsetButtonText[16] = buttonTextOne[ii][16];
                subsetButtonText[17] = buttonTextOne[ii][17];
                subsetButtonText[18] = buttonTextOne[ii][18];
                subsetButtonText[19] = buttonTextOne[ii][19];
                buttonTextWrite = write(sock, subsetButtonText, sizeof(subsetButtonText));
                ii++;
              }
              n++;
            } // Closes the 'charMultiButtonTextOne[n]' loop.

          } // Closes 'Step3' 'j == 0 && previousJ == 0' conditional.
        }      // closes 'screenCheckOne'
        previousJ = j;
////////////////
////////////////
// from other 'eventCode == 5' ?
        if (charSkip == 0) {
          continue;
        }
////////////////
////////////////













// Still 'eventCode == 6'.
        // Redefine the 'clearArea' opcode 61 packet to the current specifications.
        // XY coordinates.
        clearArea[8] = historyButton[12];
        clearArea[9] = historyButton[13];
        clearArea[10] = historyButton[14];
        clearArea[11] = historyButton[15];
        // Width and height.
        clearArea[12] = historyButton[16];
        clearArea[13] = historyButton[17];
        clearArea[14] = historyButton[18];
        clearArea[15] = historyButton[19];
        clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

        if (j == 42) {
          // History button background fill.
          historyButtonPolyfill[8] = gcID.one + gcIDSix;       // Six
          historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));

        }
        else {
          // History button background fill.
          historyButtonPolyfill[8] = gcID.one + gcIDFour;       // Four
          historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
        }
        borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));





        // Changes 'clearHistoryWindow' button when hovered.
        // 'eventCode == 6'
        if (j == 0 && historyCheck == 0) {
          // Clear history background fill.
        // todo overflow
          //printf("X %d %d wd %d %d\n", historyWindow[12], historyWindow[13], historyWindow[16], historyWindow[17]);
                                  //  historyWindow /2                          scroll background and 1/2 width of the clear button
          clearHistoryPolyfill[12] = ((historyWindow[12] + historyWindow[16]) / 2) - 10 - 15;
          clearHistoryPolyfill[13] = historyWindow[13];
           if ( ((historyWindow[14] + historyWindow[18]) - 20) > 255) {
             clearHistoryPolyfill[14] = ((historyWindow[14] + historyWindow[18]) - 20) - 255;
             clearHistoryPolyfill[15] = historyWindow[15] + 1;
           }
           else {
             clearHistoryPolyfill[14] = (historyWindow[14] + historyWindow[18]) - 20;
             clearHistoryPolyfill[15] = historyWindow[15];
           }
          clearHistoryPolyfill[16] = 50;
          clearHistoryPolyfill[17] = 0;
          clearHistoryPolyfill[18] = 20;
          clearHistoryPolyfill[19] = 0;
          //printf("  x %d %d  wd %d %d\n", clearHistoryPolyfill[12], clearHistoryPolyfill[13], clearHistoryPolyfill[16], clearHistoryPolyfill[17]);
        //  clearHistoryPolyfillWrite = write(sock, clearHistoryPolyfill, sizeof(clearHistoryPolyfill));
          x1LowCheck = 0;
          y1LowCheck = 0;
          x1HighCheck = 0;
          y1HighCheck = 0;
          x2LowCheck = 0;
          y2LowCheck = 0;
          x2HighCheck = 0;
          y2HighCheck = 0;

          //printf("x %d %d y %d %d width %d %d height %d %d\n", historyButtonPolyfill[12], historyButtonPolyfill[13], historyButtonPolyfill[14], historyButtonPolyfill[15], historyButtonPolyfill[16], historyButtonPolyfill[17], historyButtonPolyfill[18], historyButtonPolyfill[19]);
          // x2 low boundary
          if (responseWindowInput[25] >= clearHistoryPolyfill[13]) {
            x2LowCheck = 1;
            // The next comparison splits based on if the larger 'x2' number is '==' or '>'. The first 'if' has another
            // condition for the 'x1' value which asks if the mouse click input 'responseWindowInput[24]' is '>=' the
            // 'buttonBorder[j][12]' 'x1' border. If both those conditions are true, 'x1Lowcheck' is set to '1'. If they're
            // not, the second split asks if only the 'x2' is '>' 'buttonBorder[j][13]' and sets 'x1LowCheck' to '1'. Otherwise
            // 'x1LowCheck' remains '0' and a 'break;' would probably work to reduce further iterations.
            if (responseWindowInput[25] == clearHistoryPolyfill[13] && responseWindowInput[24] >= clearHistoryPolyfill[12]) {
              x1LowCheck = 1;
            }
            else if (responseWindowInput[25] > clearHistoryPolyfill[13]) {
              x1LowCheck = 1;
            }
          }
          // 'y2' low is identical to the above explanation.
          if (responseWindowInput[27] >= clearHistoryPolyfill[15]) {
            y2LowCheck = 1;
            if (responseWindowInput[27] == clearHistoryPolyfill[15] && responseWindowInput[26] >= clearHistoryPolyfill[14]) {
              y1LowCheck = 1;
            }
            else if (responseWindowInput[27] > clearHistoryPolyfill[15]) {
              y1LowCheck = 1;
            }
          }


          // 'x2' high border reverses the greater than '>' comparisions to less than '<' and follows the same logic.
          // x2 high
          if (responseWindowInput[25] <= (clearHistoryPolyfill[13] + clearHistoryPolyfill[17]) ) {
            x2HighCheck = 1;
            if (responseWindowInput[25] == (clearHistoryPolyfill[13] + clearHistoryPolyfill[17]) && responseWindowInput[24] <= (clearHistoryPolyfill[12] + clearHistoryPolyfill[16]) ) {
              x1HighCheck = 1;
            }
            else if (responseWindowInput[25] < (clearHistoryPolyfill[13] + clearHistoryPolyfill[17]) ) {
              x1HighCheck = 1;
            }
          }
          // y2 high
          if (responseWindowInput[27] <= (clearHistoryPolyfill[15] + clearHistoryPolyfill[19]) ) {
            y2HighCheck = 1;
            if (responseWindowInput[27] == (clearHistoryPolyfill[15] + clearHistoryPolyfill[19]) && responseWindowInput[26] <= (clearHistoryPolyfill[14] + clearHistoryPolyfill[18]) ) {
              y1HighCheck = 1;
            }
            else if (responseWindowInput[27] < (clearHistoryPolyfill[15] + clearHistoryPolyfill[19]) ) {
              y1HighCheck = 1;
            }
          }

          // If all the checks are true, the appropriate button is used for input.
          if (x2LowCheck == 1) {
            if (y2LowCheck == 1) {
              if (x2HighCheck == 1) {
                if (y2HighCheck == 1) {
                  if (x1LowCheck == 1) {
                    if (y1LowCheck == 1) {
                      if (x1HighCheck == 1) {
                        if (y1HighCheck == 1) {
          // Button check 'j' usually indicates button or keyboard press for
          // ASCII but this 'j' indicates 'clearHistory'.
                          j = 46;
                          //printf("button '  %d  '\n", j);
                        }
                      }
                    }
                  }
                }
              }
            }
          }

          // 'j' is not a button.
          if (x2LowCheck == 0) {
            j = 0;
          }
          if (y2LowCheck == 0) {
            j = 0;
          }
          if (x2HighCheck == 0) {
            j = 0;
          }
          if (y2HighCheck == 0) {
            j = 0;
          }
          if (x1LowCheck == 0) {
            j = 0;
          }
          if (y1LowCheck == 0) {
            j = 0;
          }
          if (x1HighCheck == 0) {
            j = 0;
          }
          if (y1HighCheck == 0) {
            j = 0;
          }
// Change the background fill on hover.
          if (j == 46) {
            clearHistoryPolyfill[8] = gcID.one + gcIDSix;
          }
          else {
            clearHistoryPolyfill[8] = gcID.one + gcIDFour;
          }
          // Return 'j' back to '0'.
          j = 0;
        } // Closes 'clearHistory' button hover.






//bookmark2 - eventCode 6
        if (historyCheck == 1) {
          // Redefine the 'clearArea' opcode 61 packet to the current specifications.
          // XY coordinates.
          clearArea[8] = historyButton[12];
          clearArea[9] = historyButton[13];
          clearArea[10] = historyButton[14];
          clearArea[11] = historyButton[15];
          // Width and height.
          clearArea[12] = historyButton[16];
          clearArea[13] = historyButton[17];
          clearArea[14] = historyButton[18];
          clearArea[15] = historyButton[19];
          clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
          //printf("write the history button\n");

            //historyButtonPolyfill[8] = gcID.one + gcIDSix;
          historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
          borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));

          // Calculates the coordinates for one 45 degree arc and mirrors for the other 7.
          i = 0;      // x
          m = 10;     // radius
          j = m;      // y = R (radius)
          k = 1 - j;  // P = 1 - R
          // The loop draws points 0-j at the same time for each 1/8 of the circle.
          // Offset centers the circle.
          xOffset = 12;
          yOffset = 12;

          while (i <= j) {
            // Visually starts drawing at the bottom of the circle since
            // screen coordinates 'y' are drawn upside down but it's the
            // top of the circle mathematically.
            if (k < 0) {
              k = k + ((2 * i) + 1);
            }
            else if (k >= 0) {
              j--;
              k = k + ((2 * (i - j)) + 1);
            }
            //printf("x %d  y %d  p %d\n", i, j, k);
            //printf("i %d\n", i);
            // They are numbered clockwise.
            // 1) (x, -y)
            polyPoint[12] = (historyButton[12] + xOffset) + i;
            polyPoint[13] = historyButton[13];
            polyPoint[14] = historyButton[14] + yOffset - j;
            polyPoint[15] = historyButton[15];
            polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
            // These two arcs are not skipped
            // 2) (y, -x)
            polyPoint[12] = (historyButton[12] + xOffset) + j;
            polyPoint[13] = historyButton[13];
            polyPoint[14] = (historyButton[14] + yOffset) - i;
            polyPoint[15] = historyButton[15];
            //polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
            // 3) (y, x)
            polyPoint[12] = (historyButton[12] + xOffset) + j;
            polyPoint[13] = historyButton[13];
            polyPoint[14] = (historyButton[14] + yOffset) + i;
            polyPoint[15] = historyButton[15];
            //polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));

            // 'write()' the arrow using the last coordinate of the third 1/8.
            if (i == j) {
              // First point.
              polyLine[12] = polyPoint[12] - 2;
              polyLine[13] = polyPoint[13];
              polyLine[14] = polyPoint[14] - 2;
              polyLine[15] = polyPoint[15];
              // Second point.
              polyLine[16] = polyPoint[12] + 1;
              polyLine[17] = polyPoint[13];
              polyLine[18] = polyPoint[14] - 5;
              polyLine[19] = polyPoint[15];
              // Third point.
              polyLine[20] = polyPoint[12] + 3;
              polyLine[21] = polyPoint[13];
              polyLine[22] = polyPoint[14] - 1;
              polyLine[23] = polyPoint[15];
              polyLineWrite = write(sock, polyLine, sizeof(polyLine));
            }

            // 4) (x, y)
            polyPoint[12] = (historyButton[12] + xOffset) + i;
            polyPoint[13] = historyButton[13];
            polyPoint[14] = (historyButton[14] + yOffset) + j;
            polyPoint[15] = historyButton[15];
            polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
            // 5) (-x, y)
            polyPoint[12] = (historyButton[12] + xOffset) - i;
            polyPoint[13] = historyButton[13];
            polyPoint[14] = (historyButton[14] + yOffset) + j;
            polyPoint[15] = historyButton[15];
            polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
            // 6) (-y, -x)
            polyPoint[12] = (historyButton[12] + xOffset) - j;
            polyPoint[13] = historyButton[13];
            polyPoint[14] = (historyButton[14] + yOffset) + i;
            polyPoint[15] = historyButton[15];
            polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
            // 7) (-y, -x)
            polyPoint[12] = (historyButton[12] + xOffset) - j;
            polyPoint[13] = historyButton[13];
            polyPoint[14] = (historyButton[14] + yOffset) - i;
            polyPoint[15] = historyButton[15];
            polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
            // 8) (-x, -y)
            polyPoint[12] = (historyButton[12] + xOffset) - i;
            polyPoint[13] = historyButton[13];
            polyPoint[14] = (historyButton[14] + yOffset) - j;
            polyPoint[15] = historyButton[15];
            polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
            i++;
          }
          // gcIDSeven; - smaller font.
          // 'write()' the 'h'.
          historyText[12] = historyButton[12] + 7;                   // X
          historyText[13] = historyButton[13];
          historyText[14] = historyButton[14] + 18;                   // + 22.5; // Y
          historyText[15] = historyButton[15];
          historyText[16] = 1;                                   // length of the string
          historyText[17] = 0;                                   // horizontal shift between characters
          historyText[18] = 'h';                                 // The text strings (STRING8).
          historyText[19] = 0;
          buttonTextWrite = write(sock, historyText, sizeof(historyText));
        }
        else if (historyCheck == 0) {
          // Clear the previous button symbol.
          // XY coordinates.
          clearArea[8] = historyButton[12];
          clearArea[9] = historyButton[13];
          clearArea[10] = historyButton[14];
          clearArea[11] = historyButton[15];
          // Width and height.
          clearArea[12] = historyButton[16];
          clearArea[13] = historyButton[17];
          clearArea[14] = historyButton[18];
          clearArea[15] = historyButton[19];
          clearAreaWrite = write(sock, clearArea, sizeof(clearArea));

            //historyButtonPolyfill[8] = gcID.one + gcIDSix;
          historyButtonPolyfillWrite = write(sock, historyButtonPolyfill, sizeof(historyButtonPolyfill));
          borderRectangleWrite = write(sock, historyButton, sizeof(historyButton));

          // Calculates the coordinates for one 45 degree arc and mirrors for the other 7.
          i = 0;      // x
          m = 10;     // radius
          j = m;      // y = R (radius)
          k = 1 - j;  // P = 1 - R
          // The loop draws points 0-j at the same time for each 1/8 of the circle.
          // Offset centers the circle.

          xOffset = 12;
          yOffset = 12;

          while (i <= j) {
            // Visually starts drawing at the bottom of the circle since
            // screen coordinates 'y' are drawn upside down but it's the
            // top of the circle mathematically.
            if (k < 0) {
              k = k + ((2 * i) + 1);
            }
            else if (k >= 0) {
              j--;
              k = k + ((2 * (i - j)) + 1);
            }
            //printf("x %d  y %d  p %d\n", i, j, k);
            //printf("i %d\n", i);
            // The 1/8 arcs are numbered clockwise and
            // these arcs are skipped:
            //   2) (y, -x)
            //   3) (y, x)
            //   6) (-y, -x)
            //   7) (-y, -x)

            // 'write()' the horizontal lines using the first
            // point from 1-8 and 4-5. The third point is repeated
            // to reuse 'polyLine' char[] from the history button.
            if (i == 5) {
              // 1) (x, -y)
              // First point.
              polyLine[12] = (historyButton[12] + xOffset) + i;
              polyLine[13] = historyButton[13];
              polyLine[14] = (historyButton[14] + yOffset) - j;
              polyLine[15] = historyButton[15];
              // 8) (-x, -y)
              // Second point.
              polyLine[16] = (historyButton[12] + xOffset) - i;
              polyLine[17] = historyButton[13];
              polyLine[18] = (historyButton[14] + yOffset) - j;
              polyLine[19] = historyButton[15];
              // Third point.
              polyLine[20] = polyLine[16];
              polyLine[21] = polyLine[17];
              polyLine[22] = polyLine[18];
              polyLine[23] = polyLine[19];
              polyLineWrite = write(sock, polyLine, sizeof(polyLine));
              // 4) (x, y)
              // First point.
              polyLine[12] = (historyButton[12] + xOffset) + i;
              polyLine[13] = historyButton[13];
              polyLine[14] = (historyButton[14] + yOffset) + j;
              polyLine[15] = historyButton[15];
              // 5) (-x, y)
              // Second point.
              polyLine[16] = (historyButton[12] + xOffset) - i;
              polyLine[17] = historyButton[13];
              polyLine[18] = (historyButton[14] + yOffset) + j;
              polyLine[19] = historyButton[15];
              // Third point.
              polyLine[20] = polyLine[16];
              polyLine[21] = polyLine[17];
              polyLine[22] = polyLine[18];
              polyLine[23] = polyLine[19];
              polyLineWrite = write(sock, polyLine, sizeof(polyLine));
            }
            // 'write()' the 1/8 corners for 1,4,5,8 and
            // vertical and horizontal lines.
            if (i > 4) {
              // 1) (x, -y)
              polyPoint[12] = (historyButton[12] + xOffset) + i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) - j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 1 and 4 right vertical line coordinate 'write()'.
              if (i == j) {
                // First point.
                polyLine[12] = polyPoint[12];
                polyLine[13] = polyPoint[13];
                polyLine[14] = polyPoint[14];
                polyLine[15] = polyPoint[15];
              }
              // 4) (x, y)
              polyPoint[12] = (historyButton[12] + xOffset) + i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) + j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 1 and 4 right vertical line coordinate 'write()' uses the last coordinate.
              if (i == j) {
                // Second point.
                polyLine[16] = polyPoint[12];
                polyLine[17] = polyPoint[13];
                polyLine[18] = polyPoint[14];
                polyLine[19] = polyPoint[15];
                // Third point.
                polyLine[20] = polyPoint[12];
                polyLine[21] = polyPoint[13];
                polyLine[22] = polyPoint[14];
                polyLine[23] = polyPoint[15];
                polyLineWrite = write(sock, polyLine, sizeof(polyLine));
              }
              // 5) (-x, y)
              polyPoint[12] = (historyButton[12] + xOffset) - i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) + j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 5 and 8 left vertical line coordinate 'write()'.
              if (i == j) {
                // First point.
                polyLine[12] = polyPoint[12];
                polyLine[13] = polyPoint[13];
                polyLine[14] = polyPoint[14];
                polyLine[15] = polyPoint[15];
              }
              // 8) (-x, -y)
              polyPoint[12] = (historyButton[12] + xOffset) - i;
              polyPoint[13] = historyButton[13];
              polyPoint[14] = (historyButton[14] + yOffset) - j;
              polyPoint[15] = historyButton[15];
              polyPointWrite = write(sock, polyPoint, sizeof(polyPoint));
              // 5 and 8 left vertical line coordinate 'write()'.
              if (i == j) {
                // Second point.
                polyLine[16] = polyPoint[12];
                polyLine[17] = polyPoint[13];
                polyLine[18] = polyPoint[14];
                polyLine[19] = polyPoint[15];
                // Third point.
                polyLine[20] = polyPoint[12];
                polyLine[21] = polyPoint[13];
                polyLine[22] = polyPoint[14];
                polyLine[23] = polyPoint[15];
                polyLineWrite = write(sock, polyLine, sizeof(polyLine));
              }
            }
            i++;
          }
/////////////
          // 'write()' the 'screen' and 'keyboard' for the button.
          // 'screen' first point.
          polyLine[12] = (historyButton[12] + xOffset) - 2;
          polyLine[13] = historyButton[13];
          polyLine[14] = (historyButton[14] + yOffset) - 5;
          polyLine[15] = historyButton[15];
          // 8) (-x, -y)
          // Second point.
          polyLine[16] = (historyButton[12] + xOffset) + 3;
          polyLine[17] = historyButton[13];
          polyLine[18] = (historyButton[14] + yOffset) - 5;
          polyLine[19] = historyButton[15];
          // Third point.
          polyLine[20] = polyLine[16];
          polyLine[21] = polyLine[17];
          polyLine[22] = polyLine[18];
          polyLine[23] = polyLine[19];
          polyLineWrite = write(sock, polyLine, sizeof(polyLine));
          i = 0;
          j = 0;
          while (i < 5) {
            // 'write()' the 'keyboard' for the button.
            //printf("i %d  j %d\n", i, j);
            // First point.
            polyLine[12] = (historyButton[12] + xOffset) + (i-1);
            polyLine[13] = historyButton[13];
            polyLine[14] = (historyButton[14] + yOffset) + (j-1); // -1;
            polyLine[15] = historyButton[15];
            // 8) (-x, -y)
            // Second point.
            polyLine[16] = (historyButton[12] + xOffset) + (i-1);
            polyLine[17] = historyButton[13];
            polyLine[18] = (historyButton[14] + yOffset) + j;
            polyLine[19] = historyButton[15];
            // Third point is repeated.
            polyLine[20] = polyLine[16];
            polyLine[21] = polyLine[17];
            polyLine[22] = polyLine[18];
            polyLine[23] = polyLine[19];
            polyLineWrite = write(sock, polyLine, sizeof(polyLine));
            // 'break' during after the second row 'write()'.
            if (i == 3 && j == 3) {
              break;
            }
            // Repeats the second row incrementing 'y' coordinate with 'j'.
            if (i == 3) {
              j = 3;
              i = 0;
            }
            // Increase 'i' or the 'x' coordiante.
            else {
              i++;
              i++;
              i++;
            }
          }

// bookmark 3 b - replaced - use for other not scrollWheel

//todo screenSizeZero/screenSizeOne 'buttonBorder' and 'buttonBorderOne'
          if (screenCheckZero == 1) {

            // 'historyWindow' is exposed.
            // x, y
            // y coordinate overflow -  previously + 2
            if ((buttonBorder[4][18] * 3) + 21 < 256 ) {
              historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21;
              historyWindowBorder[19] = 0;
            }
            else if ( (buttonBorder[4][18] * 3) + 21 > 255 && (buttonBorder[4][18] * 3) + 21 < 511 ) {
              historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 255;
              historyWindowBorder[19] = 1;
            }
            else if ( (buttonBorder[4][18] * 3) + 21 > 510 && (buttonBorder[4][18] * 3) + 21 < 766 ) {
              historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 510;
              historyWindowBorder[19] = 2;
            }
            else if ( (buttonBorder[4][18] * 3) + 21 > 765 && (buttonBorder[4][18] * 3) + 21 < 1021 ) {
              historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 765;
              historyWindowBorder[19] = 3;
            }
            else if ( (buttonBorder[4][18] * 3) + 21 > 1020 && (buttonBorder[4][18] * 3) + 21 < 1276 ) {
              historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1020;
              historyWindowBorder[19] = 4;
            }
            else if ( (buttonBorder[4][18] * 3) + 21 > 1275 && (buttonBorder[4][18] * 3) + 21 < 1531 ) {
              historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1275;
              historyWindowBorder[19] = 5;
            }
            else if ( (buttonBorder[4][18] * 3) + 21 > 1530 && (buttonBorder[4][18] * 3) + 21 < 1786 ) {
              historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1530;
              historyWindowBorder[19] = 6;
            }
            else if ( (buttonBorder[4][18] * 3) + 21 > 1785 && (buttonBorder[4][18] * 3) + 21 < 2041 ) {
              historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 1785;
              historyWindowBorder[19] = 7;
            }
            else if ( (buttonBorder[4][18] * 3) + 21 > 2040 && (buttonBorder[4][18] * 3) + 21 < 2296 ) {
              historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 2040;
              historyWindowBorder[19] = 8;
            }
            else if ( (buttonBorder[4][18] * 3) + 21 > 2295 && (buttonBorder[4][18] * 3) + 21 < 2551 ) {
              historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 21 - 2295;
              historyWindowBorder[19] = 9;
            }
            // Clear the previous 'historyWindow' contents and 'write()'
            historyWindow[12] = 0;
            historyWindow[13] = 0;
            historyWindow[14] = buttonBorder[8][14];
            historyWindow[15] = buttonBorder[8][15];
            // width, height  + n to cover the borders.
            historyWindow[18] = historyWindowBorder[18];
            historyWindow[19] = historyWindowBorder[19];

            historyWindowBorder[12] = 0;
            historyWindowBorder[13] = 0;
            historyWindowBorder[14] = buttonBorder[8][14];
            historyWindowBorder[15] = buttonBorder[8][15];

            // 'historyWindow' slide in animation.
            // Clear the window while the window retracts.
            clearArea[8] = 0;
            clearArea[9] = 0;
            clearArea[10] = historyWindow[14];
            clearArea[11] = historyWindow[15];
            //
            //
            clearArea[14] = historyWindow[18];
            clearArea[15] = historyWindow[19];
  // Width of 'historyWindow'
  j = (buttonBorder[4][16] * 3) + 21 + 50;
            historyWindow[16] = historyWindowBorder[16];
            historyWindow[17] = historyWindowBorder[17];

            // y coordinate overflow
            if (j < 256 ) {
              clearArea[12] = j + 5;
              clearArea[13] = 0;
            }
            else if ( j > 255 && j < 511 ) {
              clearArea[12] = j - 255;
              clearArea[13] = 1;
            }
            else if ( j > 510 && j < 766 ) {
              clearArea[12] = j - 510;
              clearArea[13] = 2;
            }
            else if ( j > 765 && j < 1021 ) {
              clearArea[12] = j - 765;
              clearArea[13] = 3;
            }
            else if ( j > 1020 && j < 1276 ) {
              clearArea[12] = j - 1020;
              clearArea[13] = 4;
            }
            else if ( j > 1275 && j < 1531 ) {
              clearArea[12] = j - 1275;
              clearArea[13] = 5;
            }
            else if ( j > 1530 && j < 1786 ) {
              clearArea[12] = j - 1530;
              clearArea[13] = 6;
            }
            else if ( j > 1785 && j < 2041 ) {
              clearArea[12] = j - 1785;
              clearArea[13] = 7;
            }
            else if ( j > 2040 && j < 2296 ) {
              clearArea[12] = j - 2040;
              clearArea[13] = 8;
            }
            else if ( j > 2295 && j < 2551 ) {
              clearArea[12] = j - 2295;
              clearArea[13] = 9;
            }
            // y coordinate overflow
            if (j < 256 ) {
              historyWindowBorder[16] = j;
              historyWindowBorder[17] = 0;
            }
            else if ( j > 255 && j < 511 ) {
              historyWindowBorder[16] = j - 255;
              historyWindowBorder[17] = 1;
            }
            else if ( j > 510 && j < 766 ) {
              historyWindowBorder[16] = j - 510;
              historyWindowBorder[17] = 2;
            }
            else if ( j > 765 && j < 1021 ) {
              historyWindowBorder[16] = j - 765;
              historyWindowBorder[17] = 3;
            }
            else if ( j > 1020 && j < 1276 ) {
              historyWindowBorder[16] = j - 1020;
              historyWindowBorder[17] = 4;
            }
            else if ( j > 1275 && j < 1531 ) {
              historyWindowBorder[16] = j - 1275;
              historyWindowBorder[17] = 5;
            }
            else if ( j > 1530 && j < 1786 ) {
              historyWindowBorder[16] = j - 1530;
              historyWindowBorder[17] = 6;
            }
            else if ( j > 1785 && j < 2041 ) {
              historyWindowBorder[16] = j - 1785;
              historyWindowBorder[17] = 7;
            }
            else if ( j > 2040 && j < 2296 ) {
              historyWindowBorder[16] = j - 2040;
              historyWindowBorder[17] = 8;
            }
            else if ( j > 2295 && j < 2551 ) {
              historyWindowBorder[16] = j - 2295;
              historyWindowBorder[17] = 9;
            }
            //printf("    i %d   j %d    x %d\n", i, j, ((buttonBorder[4][16] * 3) + 50 + 20 + 2) );
            // Scroll wheel track.
            // y coordinate overflow
            //printf(" before value %d\n", historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10);
            if ((historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 256 ) {
              scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10);
              scrollBackgroundPolyfill[13] = 0;
            }
            else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 255 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 511 ) {
              scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 255;
              scrollBackgroundPolyfill[13] = 1;
            }
            else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 510 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 766 ) {
              scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 510;
              scrollBackgroundPolyfill[13] = 2;
            }
            else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 765 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1021 ) {
              scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 765;
              scrollBackgroundPolyfill[13] = 3;
            }
            else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1020 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1276 ) {
              scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1020;
              scrollBackgroundPolyfill[13] = 4;
            }
            else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1275 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1531 ) {
              scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1275;
              scrollBackgroundPolyfill[13] = 5;
            }
            else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1530 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 1786 ) {
              scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1530;
              scrollBackgroundPolyfill[13] = 6;
            }
            else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 1785 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 2041 ) {
              scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 1785;
              scrollBackgroundPolyfill[13] = 7;
            }
            else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 2040 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 2296 ) {
              scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 2040;
              scrollBackgroundPolyfill[13] = 8;
            }
            else if ( (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) > 2295 && (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) < 2551 ) {
              scrollBackgroundPolyfill[12] = (historyWindowBorder[12] + (historyWindowBorder[13] * 255) + historyWindowBorder[16] + (historyWindowBorder[17] * 255) - 10) - 2295;
              scrollBackgroundPolyfill[13] = 9;
            }

            clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
            historyWindowWrite = write(sock, historyWindow, sizeof(historyWindow));
            //printf("  x %d %d\n", scrollBackgroundPolyfill[12], scrollBackgroundPolyfill[13]);
            scrollBackgroundPolyfill[14] = historyWindowBorder[14];
            scrollBackgroundPolyfill[15] = historyWindowBorder[15];
            scrollBackgroundPolyfill[16] = 10;
            scrollBackgroundPolyfill[17] = 0;
            scrollBackgroundPolyfill[18] = historyWindowBorder[18];
            scrollBackgroundPolyfill[19] = historyWindowBorder[19];
            scrollBackgroundPolyfillWrite = write(sock, scrollBackgroundPolyfill, sizeof(scrollBackgroundPolyfill));

            // x coordinate overflow.
            if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 256 ) {
              clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15);
              clearHistoryPolyfill[13] = 0;
            }
            else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 255 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 511 ) {
              clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 255;
              clearHistoryPolyfill[13] = 1;
            }
            else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 510 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 766 ) {
              clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 510;
              clearHistoryPolyfill[13] = 2;
            }
            else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 765 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1021 ) {
              clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 765;
              clearHistoryPolyfill[13] = 3;
            }
            else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1020 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1276 ) {
              clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1020;
              clearHistoryPolyfill[13] = 4;
            }
            else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1275 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1531 ) {
              clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1275;
              clearHistoryPolyfill[13] = 5;
            }
            else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1530 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 1786 ) {
              clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1530;
              clearHistoryPolyfill[13] = 6;
            }
            else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 1785 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 2041 ) {
              clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 1785;
              clearHistoryPolyfill[13] = 7;
            }
            else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 2040 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 2296 ) {
              clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 2040;
              clearHistoryPolyfill[13] = 8;
            }
            else if ( (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) > 2295 && (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) < 2551 ) {
              clearHistoryPolyfill[12] = (((historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255)) / 2) - 10 - 15) - 2295;
              clearHistoryPolyfill[13] = 9;
            }

            // y coordinate overflow
            if ((historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 256 ) {
              clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20;
              clearHistoryPolyfill[15] = 0;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 255 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 511 ) {
              clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 255;
              clearHistoryPolyfill[15] = 1;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 510 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 766 ) {
              clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 510;
              clearHistoryPolyfill[15] = 2;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 765 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1021 ) {
              clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 765;
              clearHistoryPolyfill[15] = 3;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1020 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1276 ) {
              clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1020;
              clearHistoryPolyfill[15] = 4;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1275 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1531 ) {
              clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1275;
              clearHistoryPolyfill[15] = 5;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1530 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 1786 ) {
              clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1530;
              clearHistoryPolyfill[15] = 6;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 1785 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 2041 ) {
              clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 1785;
              clearHistoryPolyfill[15] = 7;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 2040 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 2296 ) {
              clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 2040;
              clearHistoryPolyfill[15] = 8;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 > 2295 && (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 < 2551 ) {
              clearHistoryPolyfill[14] = (historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 - 2295;
              clearHistoryPolyfill[15] = 9;
            }
            //
            clearHistoryPolyfill[16] = 50;
            clearHistoryPolyfill[17] = 0;
            clearHistoryPolyfill[18] = 20;
            clearHistoryPolyfill[19] = 0;
            //printf("  x %d %d  wd %d %d\n", clearHistoryPolyfill[12], clearHistoryPolyfill[13], clearHistoryPolyfill[16], clearHistoryPolyfill[17]);
            //clearHistoryPolyfill[8] = gcID.one + gcIDFour;
            clearHistoryPolyfillWrite = write(sock, clearHistoryPolyfill, sizeof(clearHistoryPolyfill));
            historyWindowBorderWrite = write(sock, historyWindowBorder, sizeof(historyWindowBorder));
  /////////////
            // 'write()' the 'Clear' text.
            // x coordinate overflow
            if (clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 256 ) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9;
              clearHistoryButton[1] = 0;
            }
            else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 255 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 511 ) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 255;
              clearHistoryButton[1] = 1;
            }
            else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 510 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 766 ) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 510;
              clearHistoryButton[1] = 2;
            }
            else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 765 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1021 ) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 765;
              clearHistoryButton[1] = 3;
            }
            else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1020 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1276 ) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1020;
              clearHistoryButton[1] = 4;
            }
            else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1275 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1531 ) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1275;
              clearHistoryButton[1] = 5;
            }
            else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1530 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 1786 ) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1530;
              clearHistoryButton[1] = 6;
            }
            else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 1785 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 2041 ) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 1785;
              clearHistoryButton[1] = 7;
            }
            else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 2040 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 2296 ) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 2040;
              clearHistoryButton[1] = 8;
            }
            else if ( clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 > 2295 && clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 < 2551 ) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + (clearHistoryPolyfill[13] * 255) + 9 - 2295;
              clearHistoryButton[1] = 9;
            }

            // y coordinate overflow
            if (clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 256 ) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12;
              clearHistoryButton[3] = 0;
            }
            else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 255 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 511 ) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 255;
              clearHistoryButton[3] = 1;
            }
            else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 510 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 766 ) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 510;
              clearHistoryButton[3] = 2;
            }
            else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 765 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1021 ) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 765;
              clearHistoryButton[3] = 3;
            }
            else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1020 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1276 ) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1020;
              clearHistoryButton[3] = 4;
            }
            else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1275 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1531 ) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1275;
              clearHistoryButton[3] = 5;
            }
            else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1530 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 1786 ) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1530;
              clearHistoryButton[3] = 6;
            }
            else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 1785 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 2041 ) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 1785;
              clearHistoryButton[3] = 7;
            }
            else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 2040 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 2296 ) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 2040;
              clearHistoryButton[3] = 8;
            }
            else if ( clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 > 2295 && clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 < 2551 ) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + (clearHistoryPolyfill[15] * 255) + 12 - 2295;
              clearHistoryButton[3] = 9;
            }
            clearIterator = 0;
            while (clearIterator < sizeof(clearHistoryText)) {
            //  printf("clearHistoryText[%d]  %c\n", clearIterator, clearHistoryText[clearIterator]);
              //printf("  eventCode 4 x %d %d\n", clearHistoryButton[0], clearHistoryButton[1]);
              //printf("  y %d %d\n", clearHistoryButton[2], clearHistoryButton[3]);
              clearHistory[12] = clearHistoryButton[0]; // X
              clearHistory[13] = clearHistoryButton[1];
              clearHistory[14] = clearHistoryButton[2]; // Y
              clearHistory[15] = clearHistoryButton[3];
              clearHistory[18] = clearHistoryText[clearIterator];  // The text strings (STRING8).
              clearHistoryWrite = write(sock, clearHistory, sizeof(clearHistory));
              clearHistory[12] += 7;
              // y coordinate overflow
              if (clearHistory[12] < 256 ) {
                clearHistoryButton[0] = clearHistory[12];
                clearHistoryButton[1] = clearHistory[13];
              }
              else if ( clearHistory[12] > 255 ) {
                clearHistoryButton[0] = clearHistory[12] - 255;
                clearHistoryButton[1] = clearHistory[13] + 1;
              }

              clearIterator++;
            }



  //bookmark3 - eventCode 6
  ///////////
            // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
            i = 0;
            // When the amount of expressions exceed the vertical window.
            // Increments 'i' using length from 'keyInputAnswerLength[]' via 'm'.
            // The scroll up or down functionality is repeated in 'eventCode == 4' on
            // button press '4' or '5' indicating input from the scroll wheel.
            if (totalCalculations > visibleCalculations-2 && visibleCalculations != 0) {
              // 'scrollM' tracks the number of increasing starting 'm' to increment the starting length 'i'.
              m = scrollM;
              previousNewM = m-1;
              // Calculates the increased starting 'i'.
              while (previousNewM >= 0) {
                //printf("  i %d  len %d  m %d    %c\n", i, keyInputAnswerLength[m], m, charKeyInputAnswer[i]);
                i = (i + keyInputAnswerLength[previousNewM]);
                previousNewM--;
              }
            }
            else {
              i = 0;
              m = 0;
            }

            // Decrease scroll button size every 'n' 'scrollM'
            // Button height and y coordinate is based on number of calculations over the window
        // doesnt totally work unless convert to int and divide or use powers of two
        // maximum calculations: 51
            //printf("visibleCalculations %d  totalCalculations %d\n", visibleCalculations, totalCalculations);
            if (totalCalculations > visibleCalculations-2 && visibleCalculations != 0) {

            scrollButtonHeight = (historyWindow[18] / ( totalCalculations - (visibleCalculations-1)));
            // x coordinate overflow
            if (historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 256 ) {
              scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10;
              scrollButtonPolyfill[13] = 0;
            }
            else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 255 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 511 ) {
              scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 255;
              scrollButtonPolyfill[13] = 1;
            }
            else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 510 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 766 ) {
              scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 510;
              scrollButtonPolyfill[13] = 2;
            }
            else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 765 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1021 ) {
              scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 765;
              scrollButtonPolyfill[13] = 3;
            }
            else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1020 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1276 ) {
              scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1020;
              scrollButtonPolyfill[13] = 4;
            }
            else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1275 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1531 ) {
              scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1275;
              scrollButtonPolyfill[13] = 5;
            }
            else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1530 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 1786 ) {
              scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1530;
              scrollButtonPolyfill[13] = 6;
            }
            else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 1785 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 2041 ) {
              scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 1785;
              scrollButtonPolyfill[13] = 7;
            }
            else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 2040 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 2296 ) {
              scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 2040;
              scrollButtonPolyfill[13] = 8;
            }
            else if ( historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 > 2295 && historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 < 2551 ) {
              scrollButtonPolyfill[12] = historyWindow[12] + (historyWindow[13]) + historyWindow[16] + (historyWindow[17] * 255) - 10 - 2295;
              scrollButtonPolyfill[13] = 9;
            }
            // y coordinate overflow
            if (historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 256 ) {
              scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM );
              scrollButtonPolyfill[15] = 0;
            }
            else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 255 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 511 ) {
              scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 255;
              scrollButtonPolyfill[15] = 1;
            }
            else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 510 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 766 ) {
              scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 510;
              scrollButtonPolyfill[15] = 2;
            }
            else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 765 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1021 ) {
              scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 765;
              scrollButtonPolyfill[15] = 3;
            }
            else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1020 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1276 ) {
              scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1020;
              scrollButtonPolyfill[15] = 4;
            }
            else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1275 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1531 ) {
              scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1275;
              scrollButtonPolyfill[15] = 5;
            }
            else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1530 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 1786 ) {
              scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1530;
              scrollButtonPolyfill[15] = 6;
            }
            else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 1785 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 2041 ) {
              scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 1785;
              scrollButtonPolyfill[15] = 7;
            }
            else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 2040 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 2296 ) {
              scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 2040;
              scrollButtonPolyfill[15] = 8;
            }
            else if ( historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) > 2295 && historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) < 2551 ) {
              scrollButtonPolyfill[14] = historyWindow[14] + (historyWindow[15] * 255) + ( scrollButtonHeight * scrollM ) - 2295;
              scrollButtonPolyfill[15] = 9;
            }
              //printf("scrollM %d  div %d %d  window %d\n", scrollM, scrollButtonPolyfill[14], scrollButtonPolyfill[15], historyWindow[18]);
              scrollButtonPolyfill[16] = 10;
              scrollButtonPolyfill[17] = 0;
              scrollButtonPolyfill[18] = scrollButtonHeight;
              scrollButtonPolyfill[19] = 0;
              scrollButtonPolyfillWrite = write(sock, scrollButtonPolyfill, sizeof(scrollButtonPolyfill));
            }

            /////
            // y coordinate overflow
            if ((historyWindow[14] + (historyWindow[15] * 255) + 20) < 256 ) {
              keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20);
              keyInputText[15] = 0;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 255 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 511 ) {
              keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 255;
              keyInputText[15] = 1;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 510 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 766 ) {
              keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 510;
              keyInputText[15] = 2;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 765 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1021 ) {
              keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 765;
              keyInputText[15] = 3;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1020 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1276 ) {
              keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1020;
              keyInputText[15] = 4;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1275 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1531 ) {
              keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1275;
              keyInputText[15] = 5;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1530 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 1786 ) {
              keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1530;
              keyInputText[15] = 6;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 1785 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 2041 ) {
              keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 1785;
              keyInputText[15] = 7;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 2040 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 2296 ) {
              keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 2040;
              keyInputText[15] = 8;
            }
            else if ( (historyWindow[14] + (historyWindow[15] * 255) + 20) > 2295 && (historyWindow[14] + (historyWindow[15] * 255) + 20) < 2551 ) {
              keyInputText[14] = (historyWindow[14] + (historyWindow[15] * 255) + 20) - 2295;
              keyInputText[15] = 9;
            }
            // 'm' and 'n' are responsible for tracking current length and increasing y coordinate.
            n = 1;
            // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
            //i = 0;
            // Decreasing space between characters.
            j = 10;
            // Equation is 'historyWindow' right x coordinate minus the length of the char spacing.
            k = (10 * keyInputAnswerLength[m]) + 25;
            // 'write()' the history input/output arithmatic 'charKeyInputAnswer[]' in the 'historyWindow'.
            while (i < charKeyInputAnswerLength) {
              // x coordinate plus 'historyWindow' width minus the current expression's length * 10, plus 'j' for character spacing.
              previousKeyInput12 = (historyWindow[12] + (historyWindow[13] * 255) + historyWindow[16] + (historyWindow[17] * 255) - k) + j;
              //previousKeyInput12 = historyWindow[12] + j;

  // could probably delete this later
  //previousKeyInput13 = historyWindow[13] + historyWindow[17];

              if (previousKeyInput12 < 255) {
                keyInputText[12] = previousKeyInput12;
                keyInputText[13] = 0;
              }
              // Overflow for the decreasing x coordinate.
              else if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
                keyInputText[12] = previousKeyInput12 - 255;
                keyInputText[13] = 1;
              }
              else if ( previousKeyInput12 > 510 && previousKeyInput12 < 766 ) {
                keyInputText[12] = previousKeyInput12 - 510;
                keyInputText[13] = 2;
              }
              else if ( previousKeyInput12 > 765 && previousKeyInput12 < 1021 ) {
                keyInputText[12] = previousKeyInput12 - 765;
                keyInputText[13] = 3;
              }
              else if ( previousKeyInput12 > 1020 && previousKeyInput12 < 1276 ) {
                keyInputText[12] = previousKeyInput12 - 1020;
                keyInputText[13] = 4;
              }
              else if ( previousKeyInput12 > 1275 && previousKeyInput12 < 1531 ) {
                keyInputText[12] = previousKeyInput12 - 1275;
                keyInputText[13] = 5;
              }
              else if ( previousKeyInput12 > 1530 && previousKeyInput12 < 1786 ) {
                keyInputText[12] = previousKeyInput12 - 1530;
                keyInputText[13] = 6;
              }
              else if ( previousKeyInput12 > 1785 && previousKeyInput12 < 2041 ) {
                keyInputText[12] = previousKeyInput12 - 1785;
                keyInputText[13] = 7;
              }
              else if ( previousKeyInput12 > 2040 && previousKeyInput12 < 2296 ) {
                keyInputText[12] = previousKeyInput12 - 2040;
                keyInputText[13] = 8;
              }
              else if ( previousKeyInput12 > 2295 && previousKeyInput12 < 2551 ) {
                keyInputText[12] = previousKeyInput12 - 2295;
                keyInputText[13] = 9;
              }

              // 'write()' if the text coordinate is greater than the left most text window boundary.
              // Left most text window boundary.
              if ( (keyInputText[13] > historyWindow[13]) || (keyInputText[13] == historyWindow[13] && keyInputText[12] >= historyWindow[12]) ) {
                //printf("text %d %d  x coord %d %d\n", keyInputText[14], keyInputText[15], (historyWindow[14] + historyWindow[18]) - 255, 1);
                //printf("y lim %d %d\n", historyWindow[14] + historyWindow[18] - 255, keyInputText[15]);
                //printf("2nd lim %d %d\n", ((historyWindow[14] + historyWindow[18]) - 20) - 255, keyInputText[15] );
  //                  if ( (keyInputText[15] < historyWindow[15]) || (keyInputText[15] == historyWindow[15] && keyInputText[14] <= ((historyWindow[14] + historyWindow[18]) - 20))) {
                if ( (keyInputText[14] + (keyInputText[15] * 255) ) <= ( historyWindow[14] + (historyWindow[15] * 255) + historyWindow[18] + (historyWindow[19] * 255) ) - 20 ) {
                  // Vertical coordinate limit.
                  // The text string.
                  keyInputText[18] = charKeyInputAnswer[i];
                  //printf("%d %c  x %d\n", i, charKeyInputAnswer[i]);
                  keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
                }
              }
              else {
                //printf("  charSkip\n");
                // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
                //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
              //charSkip = 0;

              }
              // Increases the y coordinate when the current expression's length 'n' equals
              // that expression's length previously recorded on input with 'keyInputAnswerLength[m]'.
              // 'm' is increased and 'n' is reset as '0'. Space 'j' is also reset to '0'.
              //       m   0  1  2  3  4
              // '...l[m]' 5  7  6  ....
              //       n   5  7  6  ....
              if ( n == keyInputAnswerLength[m] ) {
                m++;
                // 'm' is ordered '1-n' height of the window. 'historyWindow' shifts text upward when
                // 'scrollM' is greater than 0 and the difference 'm - scrollM' retains the vertical spacing.
                if (scrollM > 0) {

                  if (( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 256 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) );
                    keyInputText[15] = 0;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 255 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 511 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 255;
                    keyInputText[15] = 1;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 510 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 766 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 510;
                    keyInputText[15] = 2;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 765 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1021 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 765;
                    keyInputText[15] = 3;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1020 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1276 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1020;
                    keyInputText[15] = 4;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1275 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1531 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1275;
                    keyInputText[15] = 5;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1530 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 1786 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1530;
                    keyInputText[15] = 6;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 1785 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 2041 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 1785;
                    keyInputText[15] = 7;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 2040 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 2296 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 2040;
                    keyInputText[15] = 8;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) > 2295 && ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) < 2551 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + ((m - scrollM) * 20) ) - 2295;
                    keyInputText[15] = 9;
                  }
                }
                else {
                  ////
                  if (( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 256 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) );
                    keyInputText[15] = 0;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 255 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 511 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 255;
                    keyInputText[15] = 1;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 510 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 766 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 510;
                    keyInputText[15] = 2;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 765 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1021 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 765;
                    keyInputText[15] = 3;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1020 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1276 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1020;
                    keyInputText[15] = 4;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1275 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1531 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1275;
                    keyInputText[15] = 5;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1530 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 1786 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1530;
                    keyInputText[15] = 6;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 1785 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 2041 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 1785;
                    keyInputText[15] = 7;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 2040 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 2296 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 2040;
                    keyInputText[15] = 8;
                  }
                  else if ( ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) > 2295 && ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) < 2551 ) {
                    keyInputText[14] = ( historyWindow[14] + (historyWindow[15]) + 20 + (m * 20) ) - 2295;
                    keyInputText[15] = 9;
                  }
                  ////
                }
                // char spacing '10' * the length of the next expression.
                k = (10 * keyInputAnswerLength[m]) + 25;
                j = 0;
                n = 0;
              }
              // Length of the current arithmatic (starts at '1').
              n++;
              // Entire historical char[].
              i++;
              // Space incrementer.
              j = j + 10;
            }
          }  // Closes the 'screenCheckZero == 1'

///////////

          if (screenCheckOne == 1) {
          }  // Closes the 'screenCheckOne == 1'

///////////

        }  // Closes the 'historyCheck == 0'
        j = 0;





      }          // 'if'       event code 6 else close













      //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
      //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
      // When a GUI button or keyboard button is pressed, 'buttonPressCheck = 1' and the values from 'eventCode == 2' or 'eventCode == 4' are sent to this conditional
      // and  written to the screen and/or calculated with the array 'charKeyInput[intKeyInputIterator]'.
      if (buttonPressCheck == 1) {
        buttonPressCheck = 0;

        // The 'Backspace' or delete one character button.
        // Otherwise, assign ASCII 'keyInput' integer to the 'charKeyInput[]'.
        if (keyInputX11 == 22) {
          // Keep the '0' text if there were no other input integers.
          if (intKeyInputIterator == 0) {
            charKeyInput[0] = '0';
            charKeyInput[1] = '\0';
          }
          // This is an edge case to retain the first character as '0' if 'intKeyInputIterator' is over '0' (previous conditional).
          // 'intKeyInputIterator' is reset to '0'.
          else if (intKeyInputIterator > 0 && charKeyInput[0] == '0') {
            charKeyInput[0] = '0';
            charKeyInput[1] = '\0';
            intKeyInputIterator = 0;
          }
          // Removes one character.
          else if (intKeyInputIterator > 0) {
            // After deleting several characters, a character remains in 'charKeyInput[0]' but is removed from the screen.
            // Returns the first element as '0' and resets 'intKeyInputIterator'.
            if (intKeyInputIterator == 1 && charKeyInput[0] != '0') {
              charKeyInput[0] = '0';
              charKeyInput[1] = '\0';
              intKeyInputIterator = 0;
            }
            // The actual 'Backspace' to remove one character by overwriting the previous character and
            // subtract 'intKeyInputIterator' for the next iteration.
            // This means there are two '\0' i.e.
            //                                   charKeyInput[0] = '3';
            //                                   charKeyInput[1] = '2';
            //                                   charKeyInput[2] = '\0';
            //                                   charKeyInput[3] = '\0';
            else {
              intKeyInputIterator--;
              charKeyInput[intKeyInputIterator] = '\0';
              intKeyInputIterator--;
            }
          }
          keyInputX11 = 0;
        }
        // 'charKeyInput[]' is populated with ASCII integers from 'keyInput'.
        else {
          // Remove '0' from the first element.
          if (charKeyInput[0] == '0') {
            charKeyInput[0] = keyInput;
            charKeyInput[1] = '\0';
            intKeyInputIterator = 0;
          }
          // Otherwise the current 'intKeyInputIterator' element is set with 'keyInput'.
          else {
            charKeyInput[intKeyInputIterator] = keyInput;
            charKeyInput[intKeyInputIterator+1] = '\0';
          }
        }
        // To prevent the 'Shift', 'Enter', or '=' button from adding a blank character or removing the first '0' character.
        // Right 'Shift'         Left 'Shift'         'Enter'           'c' or clear      // The screen was clicked but not on a button.
        if (keyInputX11 == 62 || keyInputX11 == 50 || keyInput == 61 || keyInput == 99 || keyInput == 0) { //
          //printf("Shift %d\n", keyInputX11);
          // Keep the '0' text if there were no other input integers.
          if (intKeyInputIterator == 0) {
            charKeyInput[0] = '0';
            charKeyInput[1] = '\0';
          }
          // This is an edge case to retain the first character as '0' if 'intKeyInputIterator' is over '0' (two conditionals ago).
          // 'intKeyInputIterator' is reset to '0'.
          else if (intKeyInputIterator > 0 && charKeyInput[0] == '0') {
            charKeyInput[0] = '0';
            charKeyInput[1] = '\0';
            intKeyInputIterator = 0;
          }
          // Doesn't add a new character.
          else if (intKeyInputIterator > 0) {
            charKeyInput[intKeyInputIterator] = '\0';
            intKeyInputIterator--;
          }
        }
        // Input and display fill.
        //textPolyfill[16] = textButtonLowWidth;
        //textPolyfill[17] = textButtonHighWidth;

//update coordinates for screensize change

        // Clear the previous 'textBorder' contents and 'write()'
        // XY coordinates.
        clearArea[8] = textBorder[12];
        clearArea[9] = textBorder[13];
        clearArea[10] = textBorder[14];
        clearArea[11] = textBorder[15];
        // Width and height.
        clearArea[12] = textBorder[16];
        clearArea[13] = textBorder[17];
        clearArea[14] = textBorder[18];
        clearArea[15] = textBorder[19];
        clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
        // Might not need these in the 'eventCode == 12' or 'eventCode == 22'.
        textPolyfillWrite = write(sock, textPolyfill, sizeof(textPolyfill));
        // 'write()' the 'textBorder' since it's blocked by the textBorder polyfill.
        textBorderWrite = write(sock, textBorder, sizeof(textBorder));

////////////////////////////////
///////////////////////////////

        // 'write()' the input text.
            // 'Enter' or '=' was not pressed and no calculation occurs.
        // Input window default values are " charKeyInput[0] != '0' && charKeyInput[1] != '\0'  ".
        // Also 'historyCheck != 2' since that value indicates the 'historyWindow' was just closed.
        if (charKeyInput[0] != '\0' && keyInput != 61) {

//          printf("charKeyInput[%d] %c\n", intKeyInputIterator, charKeyInput[intKeyInputIterator]);

          // For the text box input window.
          // Overflow for the y coordinate
          if ((textBorder[14] + 22.5) > 255) {
            keyInputText[14] = (textBorder[14] + 55) - 255;
            keyInputText[15] = textBorder[15] + 1 ;
          }
          else {
            keyInputText[14] = textBorder[14] + 55;
            keyInputText[15] = textBorder[15];
          }
          // Count is '0'
          i = 0;
          // Space between characters.
          j = 10;
          // The starting offset is subtracted from the coordinates for the first character and
          // is the number of characters in the array 'charKeyInput[intKeyInputIterator]' multiplied
          // by the space between characters 'j'.
          k = (j * (intKeyInputIterator + 1));
          while (i < intKeyInputIterator + 1) {
            //printf("no overflow: %d\n", (textBorder[12] - 5 + textBorder[16] - k) + j);

            // ASCII 40 and 41 conditional has been met. todo
            if (previousKeyStart == 1) {
              //printf("charKeyInput %c\n", charKeyInput);
              previousKeyStart = 0;
              // Replace the parentheses i.e. (1+1) with the answer at character
              // 'i' in 'charKeyInput[i]' when evaluating step 1:
              // 0 i.e. ' (1 + 1) * 3 =
              // 1        (2)     * 3 =
              // 2                    = 6
              m = i;
            }
            // '-15' is an arbitrary number to make the text fit in the box.
            previousKeyInput12 = (textBorder[12] - 15 + textBorder[16] - k) + j;
            previousKeyInput13 = textBorder[13] + textBorder[17];
            // Overflow for the decreasing x coordinate.
            if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
              keyInputText[12] = previousKeyInput12 - 255;
              keyInputText[13] = previousKeyInput13 + 1;
            }
            else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
              keyInputText[12] = previousKeyInput12;
              keyInputText[13] = previousKeyInput13;
            }
            else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
              keyInputText[12] = previousKeyInput12 + 255;
              keyInputText[13] = previousKeyInput13 - 1;
            }
            else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
              keyInputText[12] = previousKeyInput12 + 510;
              keyInputText[13] = previousKeyInput13 - 2;
            }
            else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
              keyInputText[12] = previousKeyInput12 + 765;
              keyInputText[13] = previousKeyInput13 - 3;
            }
            else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
              keyInputText[12] = previousKeyInput12 + 1020;
              keyInputText[13] = previousKeyInput13 - 4;
            }
            else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
              keyInputText[12] = previousKeyInput12 + 1275;
              keyInputText[13] = previousKeyInput13 - 5;
            }
            else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
              keyInputText[12] = previousKeyInput12 + 1530;
              keyInputText[13] = previousKeyInput13 - 6;
            }
            else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
              keyInputText[12] = previousKeyInput12 + 1785;
              keyInputText[13] = previousKeyInput13 - 7;
            }
            else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
              keyInputText[12] = previousKeyInput12 + 2040;
              keyInputText[13] = previousKeyInput13 - 8;
            }
            else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
              keyInputText[12] = previousKeyInput12 + 2295;
              keyInputText[13] = previousKeyInput13 - 9;
            }
            // 'write()' if the text coordinate is greater than the left most text window boundary.
            // Left most text window boundary.
            if ((keyInputText[13] > textBorder[13]) || (keyInputText[13] == textBorder[13] && keyInputText[12] >= textBorder[12]) ) {
              //printf("char[%d] %c\n", i, charKeyInput[i]);
              //printf("  keyInputText[12] %d  keyInputText[13] %d\n", keyInputText[12], keyInputText[13]);
              // The text string.
              keyInputText[18] = charKeyInput[i];
              keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
            }
            else {
              //printf("  charSkip\n");
              // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
              //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
              charSkip = 0;
              //printf("  not writtenchar[%d * %d] %c\n", i, charSkip, charKeyInput[i]);
            }
            i++;
            // Space incrementer.
            j = j + 10;
          }    // Closes the 'while' loop.
          //printf("\n");
          // Zeros 'keyInput' and increments for the next character in the input window.
//          keyInput = '\0';
          intKeyInputIterator++;

        } // Closes if charKeyInput[0] != '0' && keyInput != 61.
        // If the 'Enter' sign was clicked.
        else if (keyInput == 61) {
          // Avoids repeating a calculation if the text button is pressed.
          // 'keyInputAnswer.string' and 'answer' use heap memory in the calculation and have to be 'malloc()'.

          // Prior conditional removes the '=' since functions 'arithmaticInput()' and 'fileLog()' require input i.e '1  -    1'.
          // '=' is never written in 'charKeyInput[]' before the calculation to avoid confusion.
          intKeyInputIterator++;
          //printf("charKeyInput: %s  intKeyInputIterator  %d\n", charKeyInput, intKeyInputIterator);
          // The commandline text promts the user with the function 'charUserInput()' from "userInput.c". This step is skipped since the
          // character array 'charKeyInput' is specified in the text or button input from this file "window.c".
          // The commandline interface executes the calculations by sending 'charUserInput()' to 'userOutput()' in 'textUI()' from the file "interface.c".
          // The 'char[]' is sent to 'outputArithmatic()' in "userInput.c" and formats the string with 'inputFormat()'. Finally 'inputArithmatic()'
          // sorts the input string for '+', '-', '*', etc. The binary functions use several transformations to convert between datatypes before performing
          // basic arithmatic using loops to increment the binary characters. Since the limit is 255 and integers also have a maximum digit, the output is also around 200.
          // The steps are detailed in "arithmatic.c", "arithmaticSteps.c", "binaryChar.c", and several computer science colleges before returning a decimal 'answer'.
          // The next step is looping these calculations to return a greater array of numbers.
          if (historyJ == 0) {
            answer = outputArithmatic(charKeyInput);
            //free(answer); free() below text.
            // Minimal memory usage since the answer is between 1-3 characters and doesn't add more heap.
            // Otherwise you would have to list each function until the 'char' version of the 'int'.
            //printf("  answer  %s\n", answer);
            // The length is required to append the answer to the text window's input (i.e. 1 + 1 = 2).
            answerLength = charLength(answer);
            // Log the answer using functions from 'userOutput()' in "interface.c".
            // Check to see if the file exists and format the date and time identification.
            logCheck = fileLogCheck();
            userInputTime = dateTime(logCheck);
            // Appends the date, time, user input and answer into one char[].
            // 'userInputAnswer' 'free()' in 'manualInput()' from "userInput.c".
            userInputAnswer = manualInput(userInputTime, charKeyInput, answer);
            free(userInputTime.string);
            userInputAnswer.two = logCheck;
            // Records the input calculation in file '.log'
            fileLog(userInputAnswer.string, userInputAnswer.two);
            // Reattach the '='.
            charKeyInput[intKeyInputIterator] = '=';
            charKeyInput[intKeyInputIterator + 1] = '\0';
            // Expression, '=', and 'answer'. 'keyInputAnswer.string' is 'malloc()' and 'free()' below before the 'historyWindow == 0'.
            keyInputAnswer = charAppend(charKeyInput, (intKeyInputIterator + 1), answer, answerLength, 0);
            totalCalculations++;
          }
          // 'n' expressions in 'historyWindow' written as 'visibleCalculations' and is the
          // height of the 'historyWindow[18][19]' divided by the text height '20'. Height of the
          // 'historyWindow' is the height of the button times 3 plus padding: 'buttonBorder[4][18] * 3) + 20 + 2'
          // Equation is: visibleCalculations = (historyWindow[18] / 20) - 1;
          // but 'historyWindow[18]' height is variable.
          // Does not increase 'scrollM' immediately after the 'historyWindow' is closed.
//          totalCalculations++;
//          visibleCalculations = (((buttonBorder[4][18] * 3) + 20 + 2) / 20); // Number of buttons plus the two vertical gaps.
          visibleCalculations = (((buttonBorder[4][18] * 3) + 2) / 20); // Number of buttons plus the two vertical gaps.
                                 //historyWindow[19] = buttonBorder[4][19];
          // 'scrollM' is the invisible calculations and is used for 'scrollButton' height and y coordinate.
          if (totalCalculations > visibleCalculations && visibleCalculations != 0) {
            scrollM = totalCalculations - visibleCalculations;
          }
          i = 0;
          j = 10;
          k = (j * (keyInputAnswer.one));
          // Move the expression, '=', and 'answer' above the 'answer'.
          // Overflow for the y coordinate
//todo overflow might move into the resize 'eventCode' to avoid repeated calculations
          if ((textBorder[14] + 22.5) > 255) {
            keyInputText[14] = (textBorder[14] + 25) - 255;
            keyInputText[15] = textBorder[15] + 1 ;
          }
          else {
            keyInputText[14] = textBorder[14] + 25;
            keyInputText[15] = textBorder[15];
          }
          while (i < keyInputAnswer.one) {
            //printf("no overflow: %d\n", (textBorder[12] - 5 + textBorder[16] - k) + j);
            // '-15' is an arbitrary number to make the text fit in the box.
            if ( ((textBorder[12] - 15 + textBorder[16] - k) + j ) > 255) {
              // (low X coordinate - 15 (padding) + low width + 'j' for space) - 255
              keyInputText[12] = ( (textBorder[12] - 15 + textBorder[16] - k) + j) - 255;
              // (high X coordiante + high width) + 1
              keyInputText[13] = textBorder[13] + textBorder[17] + 1;
            }
            else {
              // low X coordinate - 15 (padding) + low width + 'j' for space
              keyInputText[12] = (textBorder[12] - 15 + textBorder[16] - k) + j;
              // high X coordiante + high width
              keyInputText[13] = textBorder[13] + textBorder[17];
            }
            // '-15' is an arbitrary number to make the text fit in the box.
            previousKeyInput12 = (textBorder[12] - 15 + textBorder[16] - k) + j;
            previousKeyInput13 = textBorder[13] + textBorder[17];
            // Overflow for the decreasing x coordinate.
            if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
              keyInputText[12] = previousKeyInput12 - 255;
              keyInputText[13] = previousKeyInput13 + 1;
            }
            else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
              keyInputText[12] = previousKeyInput12;
              keyInputText[13] = previousKeyInput13;
            }
            else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
              keyInputText[12] = previousKeyInput12 + 255;
              keyInputText[13] = previousKeyInput13 - 1;
            }
            else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
              keyInputText[12] = previousKeyInput12 + 510;
              keyInputText[13] = previousKeyInput13 - 2;
            }
            else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
              keyInputText[12] = previousKeyInput12 + 765;
              keyInputText[13] = previousKeyInput13 - 3;
            }
            else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
              keyInputText[12] = previousKeyInput12 + 1020;
              keyInputText[13] = previousKeyInput13 - 4;
            }
            else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
              keyInputText[12] = previousKeyInput12 + 1275;
              keyInputText[13] = previousKeyInput13 - 5;
            }
            else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
              keyInputText[12] = previousKeyInput12 + 1530;
              keyInputText[13] = previousKeyInput13 - 6;
            }
            else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
              keyInputText[12] = previousKeyInput12 + 1785;
              keyInputText[13] = previousKeyInput13 - 7;
            }
            else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
              keyInputText[12] = previousKeyInput12 + 2040;
              keyInputText[13] = previousKeyInput13 - 8;
            }
            else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
              keyInputText[12] = previousKeyInput12 + 2295;
              keyInputText[13] = previousKeyInput13 - 9;
            }
            // 'write()' if the text coordinate is greater than the left most text window boundary.
            // Left most text window boundary.
            if ((keyInputText[13] > textBorder[13]) || (keyInputText[13] == textBorder[13] && keyInputText[12] >= textBorder[12]) ) {
              //printf("  keyInputText[12] %d  keyInputText[13] %d\n", keyInputText[12], keyInputText[13]);
              // The text string.
              // Formerly: 'charKeyInput[i]' but with the appended 'answer'
              keyInputText[18] = keyInputAnswer.string[i];
              keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
            }
            else {
              //printf("  charSkip\n");
              // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
              //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
            //charSkip = 0;
              //printf("  not writtenchar[%d * %d] %c\n", i, charSkip, charKeyInput[i]);
            }
            i++;
            // Space incrementer.
            j = j + 10;
          }



          // 'keyInput == 61' historyWindow button is pressed to close, no additional
          // values are included with this conditional but input window is still 'write()'.
          // Tracks the length of 'keyInputAnswer.one'.
          // [i]  0   5   7   4
          //  i   0   1   2   3
          if (historyJ == 0) {
            keyInputAnswerLength[answerIterator] = keyInputAnswer.one;
            //printf("keyInputAnswerLength[%d] %d\n", answerIterator, keyInputAnswerLength[answerIterator]);
            answerIterator++;
            // Send the input and calculation to the history window 'char[]'.
            // Starting length
            i = charKeyInputAnswerLength;
            // Ending length
            charKeyInputAnswerLength = charKeyInputAnswerLength + keyInputAnswer.one;
            j = 0;
            while (i < charKeyInputAnswerLength) {
              // Contains the historical calculations.
              charKeyInputAnswer[i] = keyInputAnswer.string[j];
              //printf("len[%d] %d   %c\n", i, j, charKeyInputAnswer[i]);
              i++;
              j++;
            }
            charKeyInputAnswer[i] = '\0';
          }

          // Appended answer i.e. '1+1=2'.
          free(keyInputAnswer.string);

///////////////////////////
///////////////////////////

          // 'write()' the 'answer' below the input since 'Enter' or '=' was included.
          // For the text box input window.
          // Overflow for the y coordinate
          if ((textBorder[14] + 22.5) > 255) {
            keyInputText[14] = (textBorder[14] + 55) - 255;
            keyInputText[15] = textBorder[15] + 1 ;
          }
          else {
            keyInputText[14] = textBorder[14] + 55;
            keyInputText[15] = textBorder[15];
          }
          i = 0;
          // Decreasing space between characters.
          j = 10;
          // The offfset.
          k = (j * (answerLength));
          // 'write()' the answer at the same place.
          while (i < answerLength) {
          // '-15' is an arbitrary number to make the text fit in the box.
            previousKeyInput12 = (textBorder[12] - 15 + textBorder[16] - k) + j;
            previousKeyInput13 = textBorder[13] + textBorder[17];

            // Overflow for the decreasing x coordinate.
            if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
              keyInputText[12] = previousKeyInput12 - 255;
              keyInputText[13] = previousKeyInput13 + 1;
            }
            else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
              keyInputText[12] = previousKeyInput12;
              keyInputText[13] = previousKeyInput13;
            }
            else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
              keyInputText[12] = previousKeyInput12 + 255;
              keyInputText[13] = previousKeyInput13 - 1;
            }
            else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
              keyInputText[12] = previousKeyInput12 + 510;
              keyInputText[13] = previousKeyInput13 - 2;
            }
            else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
              keyInputText[12] = previousKeyInput12 + 765;
              keyInputText[13] = previousKeyInput13 - 3;
            }
            else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
              keyInputText[12] = previousKeyInput12 + 1020;
              keyInputText[13] = previousKeyInput13 - 4;
            }
            else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
              keyInputText[12] = previousKeyInput12 + 1275;
              keyInputText[13] = previousKeyInput13 - 5;
            }
            else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
              keyInputText[12] = previousKeyInput12 + 1530;
              keyInputText[13] = previousKeyInput13 - 6;
            }
            else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
              keyInputText[12] = previousKeyInput12 + 1785;
              keyInputText[13] = previousKeyInput13 - 7;
            }
            else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
              keyInputText[12] = previousKeyInput12 + 2040;
              keyInputText[13] = previousKeyInput13 - 8;
            }
            else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
              keyInputText[12] = previousKeyInput12 + 2295;
              keyInputText[13] = previousKeyInput13 - 9;
            }
            // 'write()' if the text coordinate is greater than the left most text window boundary.
            // Left most text window boundary.
            if ((keyInputText[13] > textBorder[13]) || (keyInputText[13] == textBorder[13] && keyInputText[12] >= textBorder[12]) ) {
              //printf("char[%d] %c\n", i, charKeyInput[i]);
              //printf("  keyInputText[12] %d  keyInputText[13] %d\n", keyInputText[12], keyInputText[13]);
              // The text string.
              keyInputText[18] = answer[i];
              keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
            }
            else {
              //printf("  charSkip\n");
              // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
              //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
              charSkip = 0;
              //printf("  not writtenchar[%d * %d] %c\n", i, charSkip, charKeyInput[i]);
            }
            // Retain the 'answer' for the next calculation.
            charKeyInput[i] = answer[i];
            i++;
            // Space incrementer.
            j = j + 10;
          }
          charKeyInput[i] = '\0';
          free(answer);

          // Resets for a new 'char[]' in the input window.
          //charKeyInput = malloc(255 * sizeof(char));
          intKeyInputIterator = answerLength;
          // Resets 'keyInput' from '='.
          keyInput = 0;

///////////////////////////
///////////////////////////

///////////////////////////

///////////////////////////
///////////////////////////

          // 'write()' the 'charKeyInputAnswer[i]' in the history window.
          if (historyCheck == 0) {


//bookmark4


            // Clear the previous 'historyWindow' contents and 'write()'
            // Redefine the 'clearArea' opcode 61 packet to the current specifications.
            // XY coordinates.
            clearArea[8] = historyWindow[12];
            clearArea[9] = historyWindow[13];
            clearArea[10] = historyWindow[14];
            clearArea[11] = historyWindow[15];
            // Width and height.
            clearArea[12] = historyWindow[16];
            clearArea[13] = historyWindow[17];
            clearArea[14] = historyWindow[18];
            clearArea[15] = historyWindow[19];
            clearAreaWrite = write(sock, clearArea, sizeof(clearArea));
            // x, y
            historyWindow[12] = 0;
            historyWindow[13] = 0;
            historyWindow[14] = buttonBorder[8][14];
            historyWindow[15] = buttonBorder[8][15];
            // width, height  + n to cover the borders.
            historyWindow[16] = (buttonBorder[4][16] * 4) + 20 + 2;
            historyWindow[17] = buttonBorder[4][17];
            historyWindow[18] = (buttonBorder[4][18] * 3) + 20 + 2; // Number of buttons plus the two vertical gaps.
            historyWindow[19] = buttonBorder[4][19];
            historyWindowWrite = write(sock, historyWindow, sizeof(historyWindow));

            // Scroll wheel track.
          //todo overflow
            scrollBackgroundPolyfill[12] = historyWindowBorder[12] + historyWindowBorder[16] - 10;
            scrollBackgroundPolyfill[13] = historyWindowBorder[13];
            scrollBackgroundPolyfill[14] = historyWindowBorder[14];
            scrollBackgroundPolyfill[15] = historyWindowBorder[15];
            scrollBackgroundPolyfill[16] = 10;
            scrollBackgroundPolyfill[17] = 0;

            scrollBackgroundPolyfill[18] = historyWindowBorder[18];
            scrollBackgroundPolyfill[19] = historyWindowBorder[19];
            scrollBackgroundPolyfillWrite = write(sock, scrollBackgroundPolyfill, sizeof(scrollBackgroundPolyfill));
            // Clear history background fill.
          // todo overflow
            //printf("X %d %d wd %d %d\n", historyWindow[12], historyWindow[13], historyWindow[16], historyWindow[17]);
                                    //  historyWindow /2                          scroll background and 1/2 width of the clear button
            clearHistoryPolyfill[12] = ((historyWindow[12] + historyWindow[16]) / 2) - 10 - 15;
            clearHistoryPolyfill[13] = historyWindow[13];

            if ( ((historyWindow[14] + historyWindow[18]) - 20) > 255) {
            clearHistoryPolyfill[14] = ((historyWindow[14] + historyWindow[18]) - 20) - 255;
            clearHistoryPolyfill[15] = historyWindow[15] + 1;
            }
            else {
            clearHistoryPolyfill[14] = (historyWindow[14] + historyWindow[18]) - 20;
            clearHistoryPolyfill[15] = historyWindow[15];
            }
            clearHistoryPolyfill[16] = 50;
            clearHistoryPolyfill[17] = 0;
            clearHistoryPolyfill[18] = 20;
            clearHistoryPolyfill[19] = 0;
            //printf("  x %d %d  wd %d %d\n", clearHistoryPolyfill[12], clearHistoryPolyfill[13], clearHistoryPolyfill[16], clearHistoryPolyfill[17]);
            //clearHistoryPolyfill[8] = gcID.one + gcIDFour;
            clearHistoryPolyfillWrite = write(sock, clearHistoryPolyfill, sizeof(clearHistoryPolyfill));
            // 'write()' the 'Clear' text.
            clearIterator = 0;
            // todo overflow
            if (clearHistoryPolyfill[12] + 9 > 255) {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + 9 - 255;
              clearHistoryButton[1] = clearHistoryPolyfill[13] + 1;
            }
            else {
              clearHistoryButton[0] = clearHistoryPolyfill[12] + 9;
              clearHistoryButton[1] = clearHistoryPolyfill[13];
            }
            if (clearHistoryPolyfill[14] + 10 > 255) {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + 12 - 255;
              clearHistoryButton[3] = clearHistoryPolyfill[15] + 1;
            }
            else {
              clearHistoryButton[2] = clearHistoryPolyfill[14] + 12;
              clearHistoryButton[3] = clearHistoryPolyfill[15];
            }
            while (clearIterator < sizeof(clearHistoryText)) {
            //  printf("clearHistoryText[%d]  %c\n", clearIterator, clearHistoryText[clearIterator]);
              //printf("  eventCode 4 x %d %d\n", clearHistoryButton[0], clearHistoryButton[1]);
              //printf("  y %d %d\n", clearHistoryButton[2], clearHistoryButton[3]);
              clearHistory[12] = clearHistoryButton[0]; // X
              clearHistory[13] = clearHistoryButton[1];
              clearHistory[14] = clearHistoryButton[2]; // Y
              clearHistory[15] = clearHistoryButton[3];
              clearHistory[18] = clearHistoryText[clearIterator];  // The text strings (STRING8).
              clearHistoryWrite = write(sock, clearHistory, sizeof(clearHistory));
              clearHistoryButton[0] += 7;
            // todo overflow
              if (clearHistoryButton[0] > 255) {
                clearHistoryButton[0] -= 255;
                clearHistoryButton[1] += 1;
              }
              //else {
                //;
              //}
              clearIterator++;
            }
            // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
            i = 0;
            // When the amount of expressions exceed the vertical window.
            // Increments 'i' using length from 'keyInputAnswerLength[]' via 'm'.
            // The scroll up or down functionality is repeated in 'eventCode == 4' on
            // button press '4' or '5' indicating input from the scroll wheel.
            if ( totalCalculations > visibleCalculations && visibleCalculations != 0 ) {
              // 'scrollM' tracks the number of increasing starting 'm' to increment the starting length 'i'.
              //scrollM++;
              m = scrollM;
              previousNewM = m-1;
              // Calculates the increased starting 'i'.
              while (previousNewM >= 0) {
                //printf("  i %d  len %d  m %d    %c\n", i, keyInputAnswerLength[m], m, charKeyInputAnswer[i]);
                i = (i + keyInputAnswerLength[previousNewM]);
                previousNewM--;
              }
            }
            else {
              i = 0;
              m = 0;
            }
            //printf("i %d  total len %d\n", i, charKeyInputAnswerLength);

            // Initial 'y' coordinate. Incremented after every arithmatic in the loop.
            // Overflow for the initial y coordinate
            if ((historyWindow[14] + 20 ) > 255) {
              keyInputText[14] = ( historyWindow[14] + 20 ) - 255;
              keyInputText[15] = historyWindow[15] + 1 ;
            }
            else {
              keyInputText[14] = historyWindow[14] + 20;
              keyInputText[15] = historyWindow[15];
            }
            // 'm' and 'n' are responsible for tracking current length and increasing y coordinate.
            n = 1;
            // 'i' increments the length of all of the arithmatic 'charKeyInputAnswerLength'.
            //i = 0;
            // Decreasing space between characters.
            j = 10;
            // Equation is 'historyWindow' right x coordinate minus the length of the char spacing.
            k = (10 * keyInputAnswerLength[m]) + 25;
            // 'write()' the history input/output arithmatic 'charKeyInputAnswer[]' in the 'historyWindow'.
            while (i < charKeyInputAnswerLength) {
              // x coordinate plus 'historyWindow' width minus the current expression's length * 10, plus 'j' for character spacing.
              previousKeyInput12 = (historyWindow[12] + historyWindow[16] - k) + j;
              //previousKeyInput12 = historyWindow[12] + j;
              previousKeyInput13 = historyWindow[13] + historyWindow[17];
              // Overflow for the decreasing x coordinate.
              if (previousKeyInput12 > 255 && previousKeyInput12 < 511) {
                keyInputText[12] = previousKeyInput12 - 255;
                keyInputText[13] = previousKeyInput13 + 1;
              }
              else if (previousKeyInput12 >= 0 && previousKeyInput12 < 256) {
                keyInputText[12] = previousKeyInput12;
                keyInputText[13] = previousKeyInput13;
              }
              else if ( previousKeyInput12 < 0 && previousKeyInput12 > -256 ) {
                keyInputText[12] = previousKeyInput12 + 255;
                keyInputText[13] = previousKeyInput13 - 1;
              }
              else if ( previousKeyInput12 < -255 && previousKeyInput12 > -511 ) {
                keyInputText[12] = previousKeyInput12 + 510;
                keyInputText[13] = previousKeyInput13 - 2;
              }
              else if ( previousKeyInput12 < -510 && previousKeyInput12 > -766 ) {
                keyInputText[12] = previousKeyInput12 + 765;
                keyInputText[13] = previousKeyInput13 - 3;
              }
              else if ( previousKeyInput12 < -765 && previousKeyInput12 > -1021 ) {
                keyInputText[12] = previousKeyInput12 + 1020;
                keyInputText[13] = previousKeyInput13 - 4;
              }
              else if ( previousKeyInput12 < -1020 && previousKeyInput12 > -1276 ) {
                keyInputText[12] = previousKeyInput12 + 1275;
                keyInputText[13] = previousKeyInput13 - 5;
              }
              else if ( previousKeyInput12 < -1275 && previousKeyInput12 > -1531 ) {
                keyInputText[12] = previousKeyInput12 + 1530;
                keyInputText[13] = previousKeyInput13 - 6;
              }
              else if ( previousKeyInput12 < -1530 && previousKeyInput12 > -1786 ) {
                keyInputText[12] = previousKeyInput12 + 1785;
                keyInputText[13] = previousKeyInput13 - 7;
              }
              else if ( previousKeyInput12 < -1785 && previousKeyInput12 > -2041 ) {
                keyInputText[12] = previousKeyInput12 + 2040;
                keyInputText[13] = previousKeyInput13 - 8;
              }
              else if ( previousKeyInput12 < -2040 && previousKeyInput12 > -2296 ) {
                keyInputText[12] = previousKeyInput12 + 2295;
                keyInputText[13] = previousKeyInput13 - 9;
              }
              // 'write()' if the text coordinate is greater than the left most text window boundary.
              // Left most text window boundary.
              if ( (keyInputText[13] > historyWindow[13]) || (keyInputText[13] == historyWindow[13] && keyInputText[12] >= historyWindow[12]) ) {
                if ( (keyInputText[15] < 1) || (keyInputText[15] == 1 && keyInputText[14] <= ((historyWindow[14] + historyWindow[18]) - 255 - 20))) {
                  keyInputText[18] = charKeyInputAnswer[i];
                  //printf("%d %c  x %d\n", i, charKeyInputAnswer[i]);
                  keyInputTextWrite = write(sock, keyInputText, sizeof(keyInputText));
                }
              }
              else {
                //printf("  charSkip\n");
// Stops history text from leaving window with 'charSkip' -> from textInput window.
// Binary math function limit is ~14 char and isnt used atm 20261201
                // Don't add characters to 'charKeyInput[i]' when 'keyInputText' coordinates are less than the text input window on the next
                //  'eventCode == 2' keyboard press or 'eventCode == 4' button press.
                //charSkip = 0;
              }
              // Increases the y coordinate when the current expression's length 'n' equals
              // that expression's length previously recorded on input with 'keyInputAnswerLength[m]'.
              // 'm' is increased and 'n' is reset as '0'. Space 'j' is also reset to '0'.
              //       m   0  1  2  3  4
              // '...l[m]' 5  7  6  ....
              //       n   5  7  6  ....
              if ( n == keyInputAnswerLength[m] ) {
                m++;
                // 'm' is ordered '1-n' height of the window. 'historyWindow' shifts text upward when
                // 'scrollM' is greater than 0 and the difference 'm - scrollM' retains the vertical spacing.
                if (scrollM > 0) {
                  if ((historyWindow[14] + 20 + ((m - scrollM) * 20) ) > 255) {
                    keyInputText[14] = ( historyWindow[14] + 20 + ((m - scrollM) * 20) ) - 255;
                    keyInputText[15] = historyWindow[15] + 1;
                  }
                  else {
                    keyInputText[14] = historyWindow[14] + 20 + ((m - scrollM) * 20);
                    keyInputText[15] = historyWindow[15];
                  }
                }
                else {
                  if ((historyWindow[14] + 20 + (m * 20) ) > 255) {
                    keyInputText[14] = ( historyWindow[14] + 20 + (m * 20) ) - 255;
                    keyInputText[15] = historyWindow[15] + 1;
                  }
                  else {
                    keyInputText[14] = historyWindow[14] + 20 + (m * 20);
                    keyInputText[15] = historyWindow[15];
                  }
                }
                // char spacing '10' * the length of the next expression.
                k = (10 * keyInputAnswerLength[m]) + 25;
                j = 0;
                n = 0;
              }
              // Length of the current arithmatic (starts at '1').
              n++;
              // Entire historical char[].
              i++;
              // Space incrementer.
              j = j + 10;
            } // Closes the 'historyCheck == 0' while loop.

            // todo xy overflow
            // Decrease scroll button size every 'n' 'scrollM'
            // Button height and y coordinate is based on number of calculations over the window
        // char number doesnt totally work unless convert to int and divide or use powers of two
        // maximum calculations: 51
///////////////
            if (totalCalculations > visibleCalculations && visibleCalculations != 0) {
              scrollButtonHeight = (historyWindow[18] / (totalCalculations - (visibleCalculations-1)));
              scrollButtonPolyfill[12] = historyWindow[12] + historyWindow[16] - 10;
              scrollButtonPolyfill[13] = historyWindow[13];
              if (historyWindow[14] + ( scrollButtonHeight * scrollM ) > 255) {
                scrollButtonPolyfill[14] = (historyWindow[14] + ( scrollButtonHeight * scrollM )) - 255;
                scrollButtonPolyfill[15] = historyWindow[15] + 1;
              }
              else {
                scrollButtonPolyfill[14] = historyWindow[14] + ( scrollButtonHeight * scrollM );
                scrollButtonPolyfill[15] = historyWindow[15];
              }
              scrollButtonPolyfill[16] = 10;
              scrollButtonPolyfill[17] = 0;
              scrollButtonPolyfill[18] = scrollButtonHeight;
              scrollButtonPolyfill[19] = 0;
              scrollButtonPolyfillWrite = write(sock, scrollButtonPolyfill, sizeof(scrollButtonPolyfill));
            }
            // Don't 'write()' the scroll button.
            else {
              scrollButtonHeight = 0;
            }
            // 'write()' the 'historyWindowBorder'.
            historyWindowBorder[12] = 0;
            historyWindowBorder[13] = 0;
            historyWindowBorder[14] = buttonBorder[8][14];
            historyWindowBorder[15] = buttonBorder[8][15];
            historyWindowBorder[16] = (buttonBorder[4][16] * 4) + 20 + 2;
            historyWindowBorder[17] = buttonBorder[4][17];
            historyWindowBorder[18] = (buttonBorder[4][18] * 3) + 20 + 2;
            historyWindowBorder[19] = buttonBorder[4][19];
            historyWindowBorderWrite = write(sock, historyWindowBorder, sizeof(historyWindowBorder));
          } // Closes the 'if (historyCheck == 0)'
          historyJ = 0;
        }   // Closes 'keyInput == 61' if
      } // Closes the 'buttonPressCheck == 1'
        ///////////////////////////
    }            // 'while(1)' close
  }              // 'if'       packet 'read()' bracket
}                // 'socket()' closed in serverConnect();





int serverConnect(char userPath[]) {
  // 0. Format and send X11 Connection Setup request
  // 'userPath' is 'free()' in xAuthority.
  char *charAuthorityPath = xAuthority(userPath);
  // Open the file and get MIT-MAGIC-COOKIE-1 from user's '~/.Xauthority'.
  char *req = openAuthority(charAuthorityPath);
  free(charAuthorityPath);
  // 1. Establish connection to local X server socket
  int sock = socket(AF_UNIX, SOCK_STREAM, 0);
  // printf("socket int returns: %d\n", sock);

  // From "un.h"
  struct sockaddr_un addr;
  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  // unix path - copies max 108 char using struct from "un.h"
  strncpy(addr.sun_path, "/tmp/.X11-unix/X0", sizeof(addr.sun_path) - 1);
  int intConnect = connect(sock, (struct sockaddr *)&addr, sizeof(addr));
  //printf("connect() int returns: %d\n", intConnect);

  // 2) 'write()' to 'X11' and 3) 'read()' the response to return ID data.
  //printf("Sending connection setup packet\n");
  //int intWrite = write(sock, &req, sizeof(req));

  // 'req' has 0 through 47 == 48 elements.
  int intWrite = write(sock, req, 48); // 48
  free(req);

  // getHeader();
  // printf("write() int returns: %d\n", intWrite);
  // The first response is used to calculate the length of
  // the entire response.
  int intHeaderLength = 8;
  unsigned char header[intHeaderLength];
  int intHeaderReturn = read(sock, header, intHeaderLength);
  // This is a bitwise comparison between the binary representation
  // of '3' and '147' where if either of the values is '1', the result
  // is '1'.  The '<<' shifts binary digits to the left and its equivalent
  // is (2 to the power of 8).
  // int reply_length = ((header[7] << 8) | header[6]) * 4;
  // printf("reply_length  %d\n", reply_length);
  ///////////////////////////////////////////////////////////////////////

  // The workflow without bitwise is converting
  // to 'char binary[]' as outlined in 'arithmaticSteps.c' and writing
  // a function that loops over the length of the longest binary roughly:
  // int i = 0;
  // while (i < longestBinary) {
  //   if (binaryHeader[7][i] == 1 || binaryHeader[6][i] == 1) {
  //     outputHeader[i] = 1;
  //   else {
  //     outputHeader[i] = 0;
  //   }
  //   i++;
  // }
  int baseDecimal = 2;
  int exponentDecimal = 8;
  int replyExponents = exponents(baseDecimal, exponentDecimal);
  int intResponse = ( (header[7] * (replyExponents) ) | header[6]) * 4;

  // printf("write() int returns: %d\n", intWrite);
  // '256' was the last length tested before the internet suggested
  // using two 'read()' and calculating the length of the second with
  // values from the first response to avoid overflows when
  // drawing the window.
  // int intResponse = 256;
  //int intResponse = 64;
  // If the 'read()' char[] length is '64', the requested elements are mostly in
  // 0-63 and 64 is the non-existent null-terminator. 'read()' does not include
  // a null-terminator. The parentID and windowID are calculated using the length
  // of the vendor name i.e. 'The X.org foundation'. The internet said the entire
  // 'responseHeader' from 'read()' was 100-16,000.
  //printf("replyLength     %d\n", intResponse);
  // The requested elements are in 0-63 and 64 is the non-existent
  // null-terminator. 'read()' does not include a null-terminator.
  unsigned char responseHeader[intResponse];
  int intRead = read(sock, responseHeader, intResponse);
  // / *
  //int count = 0;
  //while (count < intResponse) {
    //printf("%d  %c\n", count, responseHeader[count]);
  //  count++;
  //}
  // * /

  // Supposed to be 'intResponse'.
  //printf("read() int returns: %d\n", intRead);
  // Supposed to be '1'.
  //printf("responseHeader[0] returns: %d\n", responseHeader[0]);

  // Heap the response char[] and 'free()' in 'getWindowID()'.
  // The length is the length of 'responseHeader' 'intRead'.
  // 'strcpy()' requries a null-terminator.
  // 'readSock' is 'free()' in 'getWindowID()'
  char *readSock = malloc((intResponse + 1) * sizeof(char));
  strcpy(readSock, "a");
  int i = 0;
  while (i <= (intResponse + 1)) {
    if (i == (intResponse + 1)) {
      readSock[i] = '\0';
    }
    else {
    readSock[i] = responseHeader[i];
    }
    //printf("%d readSock: %d\n", i, readSock[i]);
    i++;
  }
  // If the server returns 1, the connection was successfull and send
  // the heap pointer 'readSock' to 'getScreenOffset()' and extract
  // the vendor length.
  if (header[0] == 1) {
    // printf("ReadSock %d\n", header[0]);
    // screenOffset + 8
    int screenOffset = getScreenOffset(readSock);
    struct fourInt windowID = getWindowID(readSock);

    struct fourInt gcID = getGCID(readSock, windowID);

    struct fourInt parentID = getParentWindowID(readSock, screenOffset);
    struct fourInt visualID = getVisualID(readSock, screenOffset);
    if (screenOffset != 0) {
      drawWindow(windowID, gcID, parentID, visualID);
    }
  }
  else {
    // Otherwise print an error message.
    printf("X11 server connection failed, check read(), write(), connect()\n.");
  }
  close(sock);
  return 0;
}


/*
    // This is from Google AI responses.
    // "c draw a window x11 without libraries"

    To draw an X11 window without using any graphics libraries (like libX11 or libxcb),
    you must communicate directly with the X Server by opening a Unix domain socket
    and manually sending raw X11 network protocol packets.

    Because the X11 Protocol is fundamentally a network protocol, a standard C program
    can bypass all dynamic linking and manually craft the byte buffers required to
    initiate the connection setup, allocate IDs, and issue a CreateWindow request.

      // The below code was in 'serverConnect()' and is replaced with 'openAuthority()'.
      // In one version the commmented out workflow returned the requested '1' that was
      // reversed with 'read()' since the request packet was 'B'. Writing the char[] to
      // heap with 'malloc()' failed at 'strcpy()' since ascii '0' are interpreted as
      // null-terminators and the remaining array values printed nonsense.

      // The next attempts included individual character spaces at '4 bytes'
      // using 4 single byte 'char' or '2 byte' ascii '0' and
      // also a single 4 byte int. The directions were confusing:
        // " The sizes of strings packed into the array must be padded to a multiple of 4 bytes.
        // "MIT-MAGIC-COOKIE-1" is 18 bytes -> needs 2 bytes padding to become 20.
        // The 16-byte cookie is already a multiple of 4 -> 0 bytes padding. "
      // 'X11' apparently expects bits from the compiler at that exact location regardless of
      // datatype byte length since a different method from the internet included another header
      // from the standard library '#include <stdint.h>' to use 'uint8_t = 1' or single byte int inste>
      // of the two byte 'short int' = 1' found in the current working 'struct xAuthorityRequest = {}'.

      // Also tried the 1 byte 'uint8_t' datatype with it's header file but decided against even though
      // <stdint.h> is standard in the C99 library. It's an unsigned char[] or positive ASCII numbers.

      // The only other imports not from the regular three or my basic implementations of C++ or
      // Python functions include data structures for using the 'socket()' function to connect to
      // 'X11' with '/tmp/.X11-unix/X0'.

      char *setupInit = malloc(13 * sizeof(char)); // {0}
      strcpy(setupInit, "a");
      short int test = 48;
      setupInit[0] = 'B';       // Big endian byte order ('l' is little endian)
      setupInit[1] = test;
      setupInit[2] = '1';  // Protocol major version
      setupInit[3] = '1';         // Protocol major version
      setupInit[4] = '0';  // Protocol minor version
      setupInit[5] = test;         // Protocol minor version
      setupInit[6] = '1';  // 'name' length
      setupInit[7] = '8';         // 'name' length
      setupInit[8] = '1';  // 'cookie' length
      setupInit[9] = '6';         // 'cookie' length
      setupInit[10] = test;
      setupInit[11] = test;
      setupInit[12] = test;
      setupInit[13] = '\0';
      // Use 'charAppend()' from "utility.c" to append each character from the cookie name.
      // Allocate extra space for 2 ascii 0 (2 byte) instead of char '0' (1 byte)
      char *name = malloc(21 * sizeof(char));
      strcpy(name, "MIT-MAGIC-COOKIE-1  ");
      struct threeInt setupMid = charAppend(setupInit, 12, name, 20, 0);
      free(setupInit);
      free(name);
      setupMid.string[30] = test;
      setupMid.string[31] = test;
      setupMid.string[32] = '\0';
      // Same method to append the cookie data without padding.
      // 'charAppend()' null terminates.
      struct threeInt setup = charAppend(setupMid.string, setupMid.one, cookie, 16, 0);
      free(setupMid.string);
      free(cookie);
      printf("Socket char length %d\n", setup.one);
      int i = 0;
      while (i <= setup.one) {
        if (setup.string[i] == '\0') {
          printf("null terminated at %d\n", i);
          //break;
        }
        else if ((setup.string[i] >= 32) && (setup.string[i] <= 126)) {
          printf("%d  %c\n", i, setup.string[i]);
        }
        else {
          printf("%d  %02x\n", i, setup.string[i]);
        }
        i++;
      }

    Length Fields: The X11 server expects sizes to be declared in 4-byte words. For instance,
    a packet size of 32 bytes means your packet length field must read 8.

    Bit Mask Values: Setting elements like background colors, event handlers, or custom borders
    requires setting a bit inside a value-mask parameter field. You then append the raw settings
    to the end of your transmission payload block.
*/
