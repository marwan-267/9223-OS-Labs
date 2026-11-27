#include <unistd.h>
#include <iostream>
#include <string>
#include <semaphore.h>


// same struct definitions as in producer file
struct entry {
    char name[11]; // required maximum length of 10 characters + null terminator
    double price;
};

struct header {
    int in;
    int out;
};
