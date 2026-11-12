<div align="center">

# Memory Manager

**A custom C memory manager with heap validation, block-boundary protection, and dynamic page management.**

![C](https://img.shields.io/badge/C-C11-A8B9CC?style=for-the-badge&logo=c&logoColor=white)
![POSIX](https://img.shields.io/badge/POSIX-Compatible-333333?style=for-the-badge&logo=linux&logoColor=white)
![Memory Management](https://img.shields.io/badge/Memory_Management-Custom-2E8B57?style=for-the-badge)

</div>

## Features

- Heap allocation and deallocation with `heap_malloc`, `heap_calloc`, `heap_realloc`, and `heap_free`.
- Heap consistency validation and pointer classification.
- Fence protection for detecting writes outside allocated blocks.
- Control-block checksums for detecting heap metadata corruption.
- Dynamic memory-page management with support for finding the largest used block.
