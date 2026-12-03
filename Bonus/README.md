# This is the Bonus Assignment for CS4420

### This assignment has several requirements:
1. Select four topics covered throughout the semester
2. Modify the XV6 Operating System
3. Test and compare
4. Use AI
5. Record a demonstration
-----------------------------------------------------------------
### These requirements were each met in different ways. 

1. Select four topics covered throughout the semester
  
The topics I selected for this project are Multithreading, First In First Out (FIFO) Buffering, 

2. Modify the XV6 Operating System
   
This was accomplished by modifying several files throughout the project. The names of the modified files and
the modifications that occurred are present in the OS_Bonus_Script.md document.

3. Test and Compare

The testing was conducted in a way that I felt was best: a test file for each Operating System to compare the changes
in the modified version to the new version. The file paths to the test files are located below, and the results
of the test are in OS_Bonus_Test_Cases.md

Modified OS test file: xv6-riscv/user/ostest.c

Original OS test file: xv6-riscv/original/xv6-riscv/user/ostest.c

4. Use AI
   
ChatGPT-6.2 was used heavily in this assignment.

5. Record a demonstration
   
The link to my YouTube channel, Beyond The Kernel, containing detailed video explanations of changes is linked below:

https://www.youtube.com/@BeyondTheKernel/videos

-----------------------------------------------------------------
Overall, I found this project to be very interesting. I thought the idea of modifying an Operating System
was quite fun and this project did not disappoint. In order to run this assignment for yourself, simply
enter the xv6-riscv repository, then run "make clean", removing all excess files, and then run "make qemu".
Once this is done, the operating system should boot, and you will be prompted for input. Simply run "ostest"
and it will run the test cases. If you would like to run the original, unmodified operating system, navigate
to xv6-riscv/original/xv6-riscv and run the same commands: "make clean", "make qemu", and "ostest".
