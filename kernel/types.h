#pragma once

typedef unsigned char  uint8;
typedef unsigned short uint16;
typedef unsigned int   uint32;
typedef unsigned long  uint64;

typedef signed char    int8;
typedef short          int16;
typedef int            int32;
typedef long           int64;

typedef uint64 usize;
typedef uint64 pte_t;      // page table entry
typedef uint64 *pagetable_t; // 512 PTEs

#define NULL ((void *)0)

typedef int bool;
#define true  1
#define false 0
