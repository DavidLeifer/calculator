# Version 0.09 Log

- Also called 'VERSION_LOG.md'.

[Main README](../README.md)

- What's new?

  - Slide out history window with scroll wheel and click.

  - Click adds historical answer to 'charKeyInput[0-2]' with '\0' and awaits for more arithmatic.

- New GUI bugs:

  - Previous calculation disappears from input window when more numbers are added.

  - Minor bug - historyWindow scrollButton randomly draws below the background when calculations (n): 4 > n < 8.
    - Probably from the historyWindow 'write()' when 'Enter' is pressed  ' else if (keyInput == 61) {} '

### Index

[Short todo](# Short todo)

[Long todo](# Long todo)

[Miscellaneous notes](# Miscellaneous notes)

[Version history](# Version History)

### Short todo

In progress: GUI feature - clear history window with button.

0.) Clear history button in window.
  a.) Reduce history window number of calculations from 8 to 7.
  b.) Clear history button 'clear'.
  c.) if (clearHistoryButton == 1) { charKeyInputAnswer[0-n] = '\0';} .

1.) y-coordinate overflow and the screenSize change.
  a.) Resize text input window.
  b.) Resize and reposition history input window button.
    i.) 'screenSizeOne' copy window 'write()' to eventCode 22 and 12 if (historyCheck == 0).
    ii.) 'screenSizeOne' -> drop down history window.

2.) Extract previous 12 calculations from .log file <- used when restarting application.
  a.) 'write()' to history window.
  b.) Documentation - "How to extract historical calculations?" (Answer: look at .log file).

Next GUI feature:

0.) Click text input window to insert number.
  a.) Coordinates of the button click 'eventCode == 4' for 'charKeyInput[]'.
  b.) Before/after coordinate for the text number.
    i.) Changes the element number in the x-coordinate spacing loop.
    ii.) Sends 'keyInput' to 'if (charKeyInput[0] != '\0' && keyInput != 61) { 'charKeyInput[element]}' .

Next arithmatic feature:

0.) Multiple calculations from input window.
  a.) Split - i.e. ((((1+10) / 2) * 3) - 1).
            - Multiply, divide, add, subtract - prevent the input window 'write()' until the calculation concludes.

### Long todo:

Math

  - Screen size 1.) non-arithmatic ( ), +-.

  - Binary division.

    - Division -> powers of 2 to reduce iterations and theres another algorithm (Newton-Raphson Division) for larger numbers.

    - Modulo division without remainder is O(1) time complexity but 10-40 CPU cycles instead of '1' when powers of 2 are used i.e. 2, 4, ... 16...etc.

    - Fractions.

    - There are decimals randomly in the char array instead of binary.

  - Screen size 1.) arithmatic buttons i.e. 'sqrt()', exponents, etc.

  - Double check if binary arithmatic can increase from 200 -> 256 otherwise cap at 128. Otherwise arithmatic calculations are from 0-200.

    - Larger numbers are reprsented by small numbers in an array using a maximum size i.e. 256 or 128 and is called arbitrary-precision arithmatic or 'bignum arithmatic'.

    - Internet also calls this 'Horner's method' and uses base-200 for the example:

```
//             250,678 / 200 = 1,253 remainder (%) = 78  (200^0)
//                             1,253 / 200 = 6 (%) = 53  (200^1)
//                                 6 < 200         = 6   (200^2)
//
//                                                 = [ 6, 53, 78] < - the 'char[]' to store the number
//           - Reconstruct:
//                                                   6 X (200^2) = 6  X 40,000 = 240,000
//                                                  53 X (200^1) = 53 X 200    = 10,600
//                                                  78 X (200^0) = 78 X 1      = 78
//                                                                             = 250,678
//
//           - Since division using 200 is a nested loop with longer time complexity, divide by 256 (2^8)
//             where the division step is O(n) since it's a power of two
//
```

Technical binary issues

    - fix inputArithmatic variable names with new struct int pointers and malloc.

    - subtraction() and addition() use same function series to convert int to char[] binary.

    - test 'fileLog()' error messages from 'subtraction()' and 'binaryInvert()'.

    - 'serverConnect()' in "window.c" has a bitwise comparison that's mostly in "binaryChar.c".

    - 'multiplication()' in "arithmaticSteps.c"

    ```
      - Probably don't need 'binaryAddCheck' for the if/else since 'intBinaryGreatTwo.three' says
        which one is longer with '0' '1' '2' but the extra int is four extra bytes.

      - ~20260901 - 'binaryAddition()' in "arithmatic.c" uses a 'freeCheck' to 'free()' the inputs and the "arithmatic.c".
        functions were changed. The deceased 'binaryAdditionTwo()' used 'free()' on the second input char[] pointer
        since 'struct binaryAdd' is both the input and the output. An 'int' check of '0' '1' '2' '3'
        is used to free in the first 'binaryAddition()', removing 'binaryAdditionTwo()' but doesn't
        reduce heap usage (actually increases stack memory by (4 * the number) of times it's used throughout
        // the entire program (~4-6 times)).
        // might not need to return the length of the char pointer or use a struct at all
        // not sure if the struct is too large since its only a 'int' a 'char pointer', and two blank 'int'.

        //struct threeInt intBinaryGreat = intBinaryCheck(intBinaryOne, intBinaryTwo);
        /////////////////////////////////////////////////////
        // or use the function since 'struct threeInt intBinaryGreatThree' has a blank char[] pointer on heap the entire while loop
        // in addition to 'struct threeInt binaryAdd' which also exists the entire time.
        // 'binaryAdd.string' and either 'zeroStep' or 'oneStep' are the same length
    ```

GUI issues

  - Text buttons - 'screenCheckZero' and sometimes 'screenCheckOne' multiple characters don't resize with the window.

  - Initial screensize '0' and 'eventCode == 12' buttons are off by several coordinates.

  - minor todo - ~20260801 - 'errorCode == 12' succeeds within 1 or 2. Should probably use a 'iteration' counter.

- Text input window issues.

      - After calculation, 'del' removes the entire string -> move to the history window

      - Starting '0' is removed when the screen resizes.

  - Input error i.e. '1 + ' and 'enter' returns 'a' <- should be nothing

  - Pressing 'Enter' after the '0' and '1' character elements without '=' or '-' resets the character array.

GUI features

  - Change the non-integer button color and '=' button color

  - Replace button polygons with points and polylines.

    - Rounded corners that increase in size with use to mimic the passage of time.

  - Disable window manager and get the device's screen dimensions.

    - Make an 'x' and minimize button to close the program.

Other notes

```
1) char *string = "Hello";
   string[0] = "Y"; -> doesn't work since pointer is immutable unlike 'malloc' -> 'strcpy'.
2) char otherString[6] = "Hello"; -> includes space for a null-terminator and can be
   returned from array with 'malloc' -> 'strcpy'.
     - sizeof(otherString) returns the length of the char[].
- Reviewed "binaryChar.c", "arithmatic.c, arithmaticSteps.c, interface.c, userInput.c"
  - line 112 the 2 'charBinary2Int()' functions exist because the first 'struct' has three
    int and one char.
3) 'const' can't be sent from "oneFile.c" to use another function from "twoFile.c" unless
   the 'const' is set as another variable with 'malloc()' or 'while{}' even if it's a
   pointer. The other function has to already accept a 'const' which limits basic
   functions from "utility.c".
4) 20260726 - 'char' pointer with 'malloc()' doesn't need 'strcpy(dest, "a")' unlike
              previous versions. It also doesn't fill the array with duplicate "a" the
              length of the 'malloc()' 'char' pointer since 'memset()' suddenly exists.
            - 'charAppend()' in "utility.c" 'strcpy()' was commented out but it might break stuff later.
```

### Miscellaneous notes

-  minor change - eventCode == 6 hover commented out the scrollButton 'write()' minimum and
-                 it wrote the button regardless of 'totalCalculations' length - might break other stuff

-  eventCode == 4 and 6 the screenSizeOne button rectangle has to be the the same size as the buttons 'write()'
-    also hover on the historyButton is still on when the window is out.

First 'charKeyInput' is now 255 * sizeof()
used to get resized several times without calloc() when removing characters but are commented out.
  - Avoiding 'charKeyInput = malloc' to not use heap memory.
  - The manual way to resize was not tested when the scrollWheel was included and was hypothesized that
  - it belonged with the 'charKeyInputAnswerLength = charKeyInputAnswerLength + keyInputAnswer.one' after
  - the calculation step (when the inputs were over the char[255] or ~51 calculation limit):

```
// Previous length 'keyInputAnswer.string' has been determined.

// if (todo resize conditional {}
/*    // Resize 'charKeyInputAnswer' when the running total
    // 'charKeyInputAnswerLength' exceeds           'previousCharKeyInputAnswerLength'
    // charKeyInputAnswerLength =  0 + 5 + 7 + 4       255 510 765 ...n
    //                           i 0   1   2   3
    if (charKeyInputAnswerLength > previousCharKeyInputAnswerLength) {
      previousCharKeyInputAnswerLength = previousCharKeyInputAnswerLength + 255;
///////////resized
      charKeyInputAnswer[previousCharKeyInputAnswerLength];
      i = 0;
      while (i < charKeyInputAnswerLength) {
        if (i > (charKeyInputAnswerLength - keyInputAnswer.one)) {
          charKeyInputAnswer[i] = keyInputAnswer.string[i];
          break;
        }
        else {
         // might have to copy this to another char array i.e. charKeyInputAnswerZero charKeyInputAnswerOne and zero out the previous one.
        /charKeyInputAnswer[i] = charKeyInputAnswer[i];
        }
        i++;
      }
    }

    else{...
*/
//todo else{...
```

- 'eventCode == 6' 'screenCheckOne' mouse movement direction prediction to reduce iterations:

```

// todo 0
// This is the only part that is needed otherwise it's '2 O(n)' <- The current loop
//   only needs to iterate over the length of the first word. Combine the starting and
//   ending character and button number in the next loop.
//   The other option is adding a ' ' in 'charMultiButtonTextOne' and changing 'eventCode == 12' and 'eventCode == 22'.

// todo 1 -> change k to predict mouse movement
// Predict if the mouse is moving up/down, left/right, or diagonal for when the number of buttons is
//   '40' i.e. a moving window (not useful for '4X5' or 20 buttons).

//int startJ = j;
//k = j;
  //printf("        j:  %d  k:  %d\n", j, k);
  // Implies mouse motion is right to left or bottom to top.
  //if (startJ < previousJ) {
  //  k--;
  //}
  //// Left to right or top to bottom.
  //else {
  //  k++;
  //}
  //k++;
  // Since 'k' starts at the last known 'j' button.
  //if (k == (numberButtons - 1)) {
  //  k = 1;
  //}
  //if (k == 0) {
  //  k = numberButtons;
  //}

```

### Version History

YYYYDDMMTTTT - Version     - Feature

202509291616 - 0.00        - C syntax notes
202605121028 - 0.00        - Binary notes and addition
202606062206 - 0.01        - Text based interface
202606152042 - 0.02        - .log file
202606261252 - 0.03        - Subtraction
202607031949 - 0.04        - Testing
202607111559 - 0.05        - X11 server credentials
202607182350 - 0.06        - X11 graphical user interface (GUI) window identification
202610120011 - 0.07        - GUI, restructure binary, and multiplication
202611010925 - 0.08        - Fix arithmatic inputs. GUI features resize screens, two button layouts, hover buttons.
202612101444 - 0.09        - History window slide out, scroll wheel, previous calculation click.


...


<End version log>
/////////////////////////////////////////////////////////////////////////////////
