#include <stdio.h>
#include <stdlib.h>
#include "heap.h"
#include "custom_unistd.h"
#include "tested_declarations.h"
#include "rdebug.h"

// przykladowe uzycie
int main() {
    heap_setup();

    heap_malloc(100);

    heap_clean();
    return 0;
}

