#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "vmtypes.h"  /* Include the header (not strictly necessary here) */

/*
    Creates a Table that Contains array indexable values for Page
    Number and Frame Number for direct translation lookaside buffer (TLB)
    or page table entry (PTE).

    @Param  {length}       Represents the int length of the constructed internal arrays
    @Return {vmTable_t*}   A pointer to the the created table which will represent either the TLB or Page Table
*/
vmTable_t* createVMtable(int length, int s3lengths[])
{
    vmTable_t* new_table = malloc(sizeof(vmTable_t));
    new_table->length = length;
    new_table->pageNums = malloc(sizeof(int) * length);
    new_table->frameNums = malloc(sizeof(int) * length);
    new_table->pointers = malloc(sizeof(int) * length);
    new_table->numUses = malloc(sizeof(int) * length);
    new_table->entryAges = malloc(sizeof(int) * length);

    new_table->initPages = malloc(sizeof(int) * s3lengths[0]);
    new_table->initFrames = malloc(sizeof(int) * s3lengths[0]);
    new_table->initUses = malloc(sizeof(int) * s3lengths[0]);
    new_table->mainPages = malloc(sizeof(int) * s3lengths[1]);
    new_table->mainFrames = malloc(sizeof(int) * s3lengths[1]);
    new_table->mainUses = malloc(sizeof(int) * s3lengths[1]);
    new_table->ghostPages = malloc(sizeof(int) * s3lengths[2]);
    new_table->ghostFrames = malloc(sizeof(int) * s3lengths[2]);

    new_table->firstLevelPages = malloc(sizeof(int) * length / 2);
    new_table->firstLevelFrames = malloc(sizeof(int) * length / 2);
    new_table->secondLevelPages = malloc(sizeof(int) * length / 2);
    new_table->secondLevelFrames = malloc(sizeof(int) * length / 2);

    new_table->pageFaultCount = 0;
    new_table->tlbHitCount = 0;
    new_table->tlbMissCount = 0;

    // Initialize the tables
    for (int i = 0; i < length; i++) {
        new_table->pageNums[i] = -1;
        new_table->frameNums[i] = -1;
        new_table->pointers[i] = 0;
        new_table->numUses[i] = 0;
        new_table->entryAges[i] = 0;
    }

    for (int i = 0; i < length / 2; i++) {
        new_table->firstLevelPages[i] = -1;
        new_table->firstLevelFrames[i] = -1;
        new_table->secondLevelPages[i] = -1;
        new_table->secondLevelFrames[i] = -1;
    }

    // Initialize S3-FIFO's tables
    // First the init queue
    for (int i = 0; i < s3lengths[0]; i++) {
        new_table->initPages[i] = -1;
        new_table->initFrames[i] = -1;
        new_table->initUses[i] = 0;    
    }
    // Next the main queue
    for (int i = 0; i < s3lengths[1]; i++) {
        new_table->mainPages[i] = -1;
        new_table->mainFrames[i] = -1;
        new_table->mainUses[i] = 0;    
    }
    // Last the ghost queue
    for (int i = 0; i < s3lengths[2]; i++) {
        new_table->ghostPages[i] = -1;
        new_table->ghostFrames[i] = -1;   
    }

    // If there is not enough memory on the heap to make a call to malloc() // Notify and Exit
    if (new_table == NULL || new_table->pageNums == NULL || new_table->frameNums == NULL || new_table->pointers == NULL || new_table->numUses == NULL 
            || new_table->initPages == NULL || new_table->initFrames == NULL || new_table->mainPages == NULL || new_table->mainFrames == NULL
            || new_table->ghostPages == NULL || new_table->ghostFrames == NULL) {
        printf("Error - Could not allocate a new Virtual Memory Addressing Table!\r\n");
        exit(-1);
    }
    return new_table;
}
/*
    Method to free dynamically allocated memory

    @Param {table} The TLB or Page Table we want to clear from memory
*/
void freeVMtable(vmTable_t** table)
{
    if ((*table)->pageNums != NULL) {
        free((*table)->pageNums);
    }
    if ((*table)->frameNums != NULL) {
        free((*table)->frameNums);
    }
    if ((*table)->pointers != NULL) {
        free((*table)->pointers);
    }
    if ((*table)->numUses != NULL) {
        free((*table)->numUses);
    }
    if ((*table)->entryAges != NULL) {
        free((*table)->entryAges);
    }
    if ((*table)->initPages != NULL) {
        free((*table)->initPages);
    }
    if ((*table)->initFrames != NULL) {
        free((*table)->initFrames);
    }
    if ((*table)->mainPages != NULL) {
        free((*table)->mainPages);
    }
    if ((*table)->mainFrames != NULL) {
        free((*table)->mainFrames);
    }
    if ((*table)->ghostPages != NULL) {
        free((*table)->ghostPages);
    }
    if ((*table)->ghostFrames != NULL) {
        free((*table)->ghostFrames);
    }
    if ((*table)->firstLevelPages != NULL) {
        free((*table)->firstLevelPages);
    }
    if ((*table)->firstLevelFrames != NULL) {
        free((*table)->firstLevelFrames);
    }
    if ((*table)->secondLevelPages != NULL) {
        free((*table)->secondLevelPages);
    }
    if ((*table)->secondLevelFrames != NULL) {
        free((*table)->secondLevelFrames);
    }    
    free(*table);
}
/*
    This function prints contents of the vmTable

    @Param {tableToView} The TLB or Page Table who's contents we want to view in console
*/
void displayTable(vmTable_t** tableToView)
{
    printf("\n********************* SEQUENCE START ****************************\n ");
    for (int i = 0; i < (*tableToView)->length; i++) {
        printf("Index(%d) := Page Number: %d\tFrame Number: %d\n", i, (*tableToView)->pageNums[i], (*tableToView)->frameNums[i]);
    }
    printf("\n********************* SEQUENCE END ***************************\n ");
}

/* DECIDED NOT TO USE DUE TO COMPLEXITY

// Initializes dramMatrix
dramMatrix* createDRAMmatrix(int frameCount, int frameSize)
{
    dramMatrix* M = malloc(sizeof(dramMatrix));
    M->rowList = malloc(frameCount*sizeof(dramNode*));
    M->columnList = malloc(frameSize*sizeof(dramNode*));
    M->rows = frameCount;
    M->columns = frameSize;
    M->freeFrame = 0;

    // If there is not enough memory to make call to malloc(), we must free memory
    if(M == NULL || M->rowList == NULL || M->columnList == NULL) {
        printf("Error - Could not allocate a new Physical Memory Matrix!\n");
        free(M);
    }

    return M;
}

*/
/*
    Creating simulated physical memory space

    @Param  {frameCount} The number of frames we want to represent in physical memory
    @Param  {blockSize}  The number of offsets we want per physical memory frame
    @Return {int**}      The dynamically allocated physical memory space
*/
int** dramAllocate(int frameCount, int blockSize)
{
    int** temp;
    temp = malloc(frameCount * sizeof(int*));
    for (int i = 0; i < frameCount; i++) {
        temp[i] = (int*)malloc(sizeof(int) * blockSize);
        for(int j = 0; j < blockSize; j++) {
            temp[i][j] = 0;
        }
    }
    // If there is not enough memory to make call to malloc() // Notify and exit
    if (temp == NULL) {
        printf("Error - Could not allocate a new Physical Memory Matrix using dramAllocate() function!\r\n");
        exit(-1);
    }
    return temp;
}
/*
    Will free dram memory after usage

    @Param {dblPtrArr}  The physical memory we want to clear
    @Param {frameCount} The number of frames in the specified physical memory
*/
void freeDRAM(int*** dblPtrArr, int frameCount)
{
  for (int i = 0; i < frameCount; i++) {
      if ((*dblPtrArr)[i] != NULL) {
          free((*dblPtrArr)[i]);
      }
  }
  free(*dblPtrArr);
}

/*
    32-Bit masking function to extract page number
    This function assumes a high order page number and
    a low order page offset

    @Param {mask}   The int masking value we will use to perform AND operation w.r.t. value
    @Param {value}  The int value we wish to mask
    @Param {shift}  The relative number of bits we want to shift right after the bitwise operation
    @Return {int}   The int representation for Page Number
*/
int getPageNumber(int mask, int value, int shift) {
   return ((value & mask)>>shift);
}

/*
    32-Bit masking function to extract physical memory offset
    This function assumes a high order page number and
    a low order page offset

    @Param {mask}   The int masking value we will use to perform AND operation w.r.t. value
    @Param {value}  The int value we wish to mask
    @Return {int}   The int representation for physical memory offset
*/
int getOffset(int mask, int value) {
   return value & mask;
}
