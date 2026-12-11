#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <string.h>
#include <alloca.h>
#include <time.h>
#include "vmtypes.h"


/*
    File:           vm_sim.c
    Name:           Tran, Don
    Date:           20 April 2018
    Course:         COMP3500 - See: www.eng.auburn.edu/files/acad_depts/csse/syllabi/comp3500.2016.pdf
*/

#define FRAME_SIZE        256       // Size of each frame
#define TOTAL_FRAME_COUNT 256       // Total number of frames in physical memory
#define PAGE_MASK         0xFF00    // Masks everything but the page number
#define OFFSET_MASK       0xFF      // Masks everything but the offset
#define SHIFT             8         // Amount to shift when bitmasking
#define TLB_SIZE          16        // size of the TLB
#define PAGE_TABLE_SIZE   256       // size of the page table
#define MAX_ADDR_LEN      10        // The number of characters to read for each line from input file.
#define PAGE_READ_SIZE    256       // Number of bytes to read

//typedef enum { false = 0, true = !false } bool; // Simple true or false boolean -- unsure if I want to use yet

/*
    vmTable is a generic struct defined type that is used to implement any
    number of caches for logical address translations. It contains the following components:
        (1) int *pageNums; // page number array
        (2) int *frameNums; // frame number array for this
        (3) int *entryAges; // the age of each entry
        (4) int length; // The table size
        (5) int pageFaultCount; // Represents number of page faults, if implemeneted as Page Table
        (6) int tlbHitCount; // Represents TLB hit count
        (7) int tlbMissCount; // Represents TLB misses
*/

vmTable_t* tlbTable; // The TLB Structure
vmTable_t* pageTable; // The Page Table
int** dram; // Physical Memory

char algo_choice; // menu stdin
char display_choice; // menu stdin


int nextTLBentry = 0; // Tracks the next available index of entry into the TLB
int nextPage = 0;  // Tracks the next available page in the page table
int nextFrame = 0; // Tracks the next available frame TLB or Page Table

int hand = TLB_SIZE - 1; // For SIEVE, points to an entry we haven't reused

// input file and backing store
FILE* address_file;
FILE* backing_store;

// how we store reads from input file
char addressReadBuffer[MAX_ADDR_LEN];
int virtual_addr;
int page_number;
int offset_number;

// Generating length of time for a function
clock_t start, end;
double cpu_time_used;
int functionCallCount = 0;

// the buffer containing reads from backing store
signed char fileReadBuffer[PAGE_READ_SIZE];

// the translatedValue of the byte (signed char) in memory
signed char translatedValue;

// Function Prototypes
void printArray(int arr[], int size);
void translateAddress(int s3lengths[3]);
void readFromStore(int pageNumber);
void tlbFIFOinsert(int pageNumber, int frameNumber);
void tlbLRUinsert(int pageNumber, int frameNumber);
void tlbLRU2insert(int pageNumber, int frameNumber);
void tlbS3FIFOinsert(int pageNumber, int frameNumber, int s3lengths[3]);
void tlbSIEVEinsert(int pageNumber, int frameNumber);
void tlb2layerFIFOinsert(int pageNumber, int frameNumber);
void tlbRandomInsert(int pageNumber, int frameNumber);
int getOldestEntry(int tlbSize);
double getAvgTimeInBackingStore();


// main opens necessary files and calls on translateAddress for every entry in the addresses file
int main(int argc, char *argv[])
{
    int s3lengths[] = {4, 12, 4}; // This array should always be length 3
    tlbTable = createVMtable(TLB_SIZE, s3lengths); // The TLB Structure
    pageTable = createVMtable(PAGE_TABLE_SIZE, s3lengths); // The Page Table
    dram = dramAllocate(TOTAL_FRAME_COUNT, FRAME_SIZE); // Physical Memory
    int translationCount = 0;
    char* algoName;

    // perform basic error checking
    if (argc != 2) {
        fprintf(stderr,"Usage: ./vm_sim [input file]\n");
        return -1;
    }

    // open the file containing the backing store
    backing_store = fopen("BACKING_STORE.bin", "rb");

    if (backing_store == NULL) {
        fprintf(stderr, "Error opening BACKING_STORE.bin %s\n","BACKING_STORE.bin");
        return -1;
    }

    // open the file containing the logical addresses
    address_file = fopen(argv[1], "r");

    if (address_file == NULL) {
        fprintf(stderr, "Error opening %s. Expecting [InputFile].txt or equivalent.\n",argv[1]);
        return -1;
    }

    printf("\nWelcome to Don's VM Simulator Version 1.0");
    printf("\nNumber of logical pages: %d\nPage size: %d bytes\nPage Table Size: %d\nTLB Size: %d entries\nNumber of Physical Frames: %d\nPhysical Memory Size: %d bytes", PAGE_TABLE_SIZE, PAGE_READ_SIZE, PAGE_TABLE_SIZE, TLB_SIZE, FRAME_SIZE, PAGE_READ_SIZE * FRAME_SIZE);


    do {
        printf("\nDisplay All Physical Addresses? [y/n]: ");
        scanf("\n%c", &display_choice);
    } while (display_choice != 'n' && display_choice != 'y');

    do {
        printf("Choose TLB Replacement Strategy [1: FIFO, 2: LRU, 3: S3-FIFO, 4: SIEVE, 5: 2LAYER, 6: RANDOM]: ");
        scanf("\n%c", &algo_choice);
    } while (algo_choice != '1' && algo_choice != '2' && algo_choice != '3' && algo_choice != '4' && algo_choice != '5' && algo_choice != '6');



    // Read through the input file and output each virtual address
    while (fgets(addressReadBuffer, MAX_ADDR_LEN, address_file) != NULL) {
        virtual_addr = atoi(addressReadBuffer); // converting from ascii to int

        // 32-bit masking function to extract page number
        page_number = getPageNumber(PAGE_MASK, virtual_addr, SHIFT);

        // 32-bit masking function to extract page offset
        offset_number = getOffset(OFFSET_MASK, virtual_addr);

        // Get the physical address and translatedValue stored at that address
        translateAddress(s3lengths);
        translationCount++;  // increment the number of translated addresses
    }

    // Determining stdout algo name for Menu
    if (algo_choice == '1') {
        algoName = "FIFO";
    }
    else if (algo_choice == '2') {
        algoName = "LRU";
    }
    else if (algo_choice == '3') {
        algoName = "S3-FIFO";
    }
    else if (algo_choice == '4') {
        algoName = "SIEVE";
    }
    else if (algo_choice == '5') {
        algoName = "2LAYER";
    }
    else if (algo_choice == '6') {
        algoName = "RANDOM";
    }

    printf("\n-----------------------------------------------------------------------------------\n");
    // calculate and print out the stats
    printf("\nResults Using %s Algorithm: \n", algoName);
    printf("Number of translated addresses = %d\n", translationCount);
    double pfRate = (double)pageTable->pageFaultCount / (double)translationCount;
    double TLBRate = (double)tlbTable->tlbHitCount / (double)translationCount;

    printf("Page Faults = %d\n", pageTable->pageFaultCount);
    printf("Page Fault Rate = %.3f %%\n",pfRate * 100);
    printf("TLB Hits = %d\n", tlbTable->tlbHitCount);
    printf("TLB Hit Rate = %.3f %%\n", TLBRate * 100);
    printf("Average time spent retrieving data from backing store: %.3f millisec\n", getAvgTimeInBackingStore());
    printf("\n-----------------------------------------------------------------------------------\n");

    // close the input file and backing store
    fclose(address_file);
    fclose(backing_store);

    // NOTE: REMEMBER TO FREE DYNAMICALLY ALLOCATED MEMORY
    freeVMtable(&tlbTable);
    freeVMtable(&pageTable);
    freeDRAM(&dram, TOTAL_FRAME_COUNT);
    return 0;
}


void printArray(int arr[], int size)
{
    for (int i = 0; i < size; i++) {
        printf("%d \n", arr[i]);
    }
}


/*
    This function takes the virtual address and translates
    into physical addressing, and retrieves the translatedValue stored
    @Param algo_type Is '1' for tlbFIFOinsert and '2' for tlbLRUinsert
 */
void translateAddress(int s3lengths[3])
{
    // I had to add s3lengths as an argument to this function so that this array can be passed into S3-FIFO

    // First try to get page from TLB
    int frame_number = -1; // Assigning -1 to frame_number means invalid initially

    // If we're using S3-FIFO, we must translate addresses a little differently
    if (algo_choice == '3') {
        // Look through the main queue
        for (int i = 0; i < s3lengths[1]; i++) {
            if (tlbTable->mainPages[i] == page_number) {
                frame_number = tlbTable->mainFrames[i];
                tlbTable->tlbHitCount++;
                break;
            }
        }
        // Look through the init queue
        for (int i = 0; i < s3lengths[0]; i++) {
            if (tlbTable->initPages[i] == page_number) {
                frame_number = tlbTable->initFrames[i];
                tlbTable->tlbHitCount++;
                break;
            }
        }
    }
    else {
        /*
            Look through the TLB to see if memory page exists.
            If found, extract frame number and increment hit count
        */
        for (int i = 0; i < tlbTable->length; i++) {
            if (tlbTable->pageNums[i] == page_number) {
                frame_number = tlbTable->frameNums[i];
                tlbTable->tlbHitCount++;
                break;
            }
        }
    }
    /*
        We now need to see if there was a TLB miss.
        If so, increment the tlb miss count and go through
        the page table to see if the page number exists. If not on page table,
        read secondary storage (dram) and increment page table fault count.
    */
    if (frame_number == -1) {
        tlbTable->tlbMissCount++; // Increment the miss count
        // walk the contents of the page table
        for (int i = 0; i < nextPage; i++) {
            if (pageTable->pageNums[i] == page_number) {  // If the page is found in those contents
                frame_number = pageTable->frameNums[i]; // Extract the frame_number
                break; // Found in pageTable
            }
        }
        // NOTE: Page Table Fault Encountered
        if (frame_number == -1) {  // if the page is not found in those contents
            pageTable->pageFaultCount++;   // Increment the number of page faults
            // page fault, call to readFromStore to get the frame into physical memory and the page table
            start = clock();
            readFromStore(page_number);
            cpu_time_used += (double)(clock() - start) / CLOCKS_PER_SEC;
            functionCallCount++;
            frame_number = nextFrame - 1;  // And set the frame_number to the current nextFrame index
        }
    }

    if (algo_choice == '1') {
        // Call function to insert the page number and frame number into the TLB
        tlbFIFOinsert(page_number, frame_number);
    }
    else if (algo_choice == '2') {
        tlbLRUinsert(page_number, frame_number);
    }
    else if (algo_choice == '3') {
        tlbS3FIFOinsert(page_number, frame_number, s3lengths);
    }
    else if (algo_choice == '4') {
        tlbSIEVEinsert(page_number, frame_number);
    }
    else if (algo_choice == '5') {
        tlb2layerFIFOinsert(page_number, frame_number);
    }
    else if (algo_choice == '6') {
        tlbRandomInsert(page_number, frame_number);
    }

    // Frame number and offset used to get the signed translatedValue stored at that address
    translatedValue = dram[frame_number][offset_number];

    // FOR TESTING -- printf("\nFrame Number: %d; Offset: %d; ", frame_number, offset_number);

    if (display_choice == 'y') {
        // output the virtual address, physical address and translatedValue of the signed char to the console
        printf("\nVirtual address: %d\t\tPhysical address: %d\t\tValue: %d", virtual_addr, (frame_number << SHIFT) | offset_number, translatedValue);
    }
}

// Function to read from the backing store and bring the frame into physical memory and the page table
void readFromStore(int pageNumber)
{
    // first seek to byte PAGE_READ_SIZE in the backing store
    // SEEK_SET in fseek() seeks from the beginning of the file
    if (fseek(backing_store, pageNumber * PAGE_READ_SIZE, SEEK_SET) != 0) {
        fprintf(stderr, "Error seeking in backing store\n");
    }

    // now read PAGE_READ_SIZE bytes from the backing store to the fileReadBuffer
    if (fread(fileReadBuffer, sizeof(signed char), PAGE_READ_SIZE, backing_store) == 0) {
        fprintf(stderr, "Error reading from backing store\n");
    }

    // Load the bits into the first available frame in the physical memory 2D array
    for (int i = 0; i < PAGE_READ_SIZE; i++) {
        dram[nextFrame][i] = fileReadBuffer[i];
    }

    // Then we want to load the frame number into the page table in the next frame
    pageTable->pageNums[nextPage] = pageNumber;
    pageTable->frameNums[nextPage] = nextFrame;

    // increment the counters that track the next available frames
    nextFrame++;
    nextPage++;


}


// Function to insert a page number and frame number into the TLB with a FIFO replacement
void tlbFIFOinsert(int pageNumber, int frameNumber)
{
    // FIFO
    // This algorithm turns the TLB into a queue of address translations.
    // Anytime we encounter a new one, we push it to the back of the queue and slide the others up one spot. The last address translation is dropped.
    // I DON'T THINK REUSED ADDRESS TRANSLATIONS ARE PUSHED TO THE BACK OF THE QUEUE. DOUBLE CHECK THIS!!!!

    int i;

    // If it's already in the TLB, break
    for (i = 0; i < nextTLBentry; i++) {
        if (tlbTable->pageNums[i] == pageNumber) {
            break;
        }
    }

    // if the number of entries is equal to the index
    if (i == nextTLBentry) {
        if (nextTLBentry < TLB_SIZE) {  // IF TLB Buffer has open positions
            tlbTable->pageNums[nextTLBentry] = pageNumber;    // insert the page and frame on the end
            tlbTable->frameNums[nextTLBentry] = frameNumber;
        }
        else { // No room in TLB Buffer

            // Replace the last TLB entry with our new entry
            tlbTable->pageNums[nextTLBentry - 1] = pageNumber;
            tlbTable->frameNums[nextTLBentry - 1] = frameNumber;

            // Then shift up all the TLB entries by 1 so we can maintain FIFO order
            for (i = 0; i < TLB_SIZE - 1; i++) {
                tlbTable->pageNums[i] = tlbTable->pageNums[i + 1];
                tlbTable->frameNums[i] = tlbTable->frameNums[i + 1];
            }
        }
    }

    // If the index is not equal to the number of entries
    else {

        for (i = i; i < nextTLBentry - 1; i++) {  // iterate through up to one less than the number of entries
            // Move everything over in the arrays
            tlbTable->pageNums[i] = tlbTable->pageNums[i + 1];
            tlbTable->frameNums[i] = tlbTable->frameNums[i + 1];
        }
        if (nextTLBentry < TLB_SIZE) {  // if there is still room in the array, put the page and frame on the end
             // Insert the page and frame on the end
            tlbTable->pageNums[nextTLBentry] = pageNumber;
            tlbTable->frameNums[nextTLBentry] = frameNumber;

        }
        else {  // Otherwise put the page and frame on the number of entries - 1
            tlbTable->pageNums[nextTLBentry - 1] = pageNumber;
            tlbTable->frameNums[nextTLBentry - 1] = frameNumber;
        }
    }
    if (nextTLBentry < TLB_SIZE) { // If there is still room in the arrays, increment the number of entries
        nextTLBentry++;
    }
}


// Function to insert a page number and frame number into the TLB with a LRU replacement
void tlbLRUinsert(int pageNumber, int frameNumber)
{
    // LRU
    // This algorithm gets rid of the address translation that we "Least Recently Used."

    bool freeSpotFound = false;
    bool alreadyThere = false;
    int replaceIndex = -1;

    // SEEK -- > Find the index to replace and increment age for all other entries
    for (int i = 0; i < TLB_SIZE; i++) {
        if ((tlbTable->pageNums[i] != pageNumber) && (tlbTable->pageNums[i] != -1)) {
            // If entry is not in TLB and not a free spot, increment its age
            tlbTable->entryAges[i]++;
        }
        else if ((tlbTable->pageNums[i] != pageNumber) && (tlbTable->pageNums[i] == -1)) {
            // Available spot in TLB found
            if (!freeSpotFound) {
                replaceIndex = i;
                freeSpotFound = true;
            }
        }
        else if (tlbTable->pageNums[i] == pageNumber) {
            // Entry is already in TLB -- Reset its age
            if(!alreadyThere) {
                tlbTable->entryAges[i] = 0;
                alreadyThere = true;
            }
        }
    }

    // REPLACE
    if (alreadyThere) {
        return;
    }
    else if (freeSpotFound) { // If we found a free spot, insert
        tlbTable->pageNums[replaceIndex] = pageNumber;    // Insert into free spot
        tlbTable->frameNums[replaceIndex] = frameNumber;
        tlbTable->entryAges[replaceIndex] = 0;
    }
    else { // No more free spots -- Need to replace the oldest entry
        replaceIndex = getOldestEntry(TLB_SIZE);
        tlbTable->pageNums[replaceIndex] = pageNumber;    // Insert into oldest entry
        tlbTable->frameNums[replaceIndex] = frameNumber;
        tlbTable->entryAges[replaceIndex] = 0;

    }
}


void tlbLRU2insert(int pageNumber, int frameNumber)
{
    // Is the next entry already in the queue? 
    for (int i = 0; i < nextTLBentry; i++) {
        if (tlbTable->pageNums[i] == pageNumber) {
            // If so, move entries that were behind it up in the queue...
            for (int j = i; j > 0; j--) {
                tlbTable->pageNums[j] = tlbTable->pageNums[j - 1];
                tlbTable->frameNums[j] = tlbTable->frameNums[j - 1];
            }
            // and put the next entry back at the start.
            tlbTable->pageNums[0] = pageNumber;
            tlbTable->frameNums[0] = frameNumber;
            return;
        }
    }

    // For every other case, just put the new entry at the front and slide everything else up
    for (int i = TLB_SIZE - 1; i > 0; i--) {
        tlbTable->pageNums[i] = tlbTable->pageNums[i - 1];
        tlbTable->frameNums[i] = tlbTable->frameNums[i - 1]; 
    }
    tlbTable->pageNums[0] = pageNumber;
    tlbTable->frameNums[0] = frameNumber;
    return;
}


void tlbS3FIFOinsert(int pageNumber, int frameNumber, int s3lengths[3])
{
    // S3-FIFO
    
    // First, search each queue for the correct translation
    // If we find it in the init queue, increment it's number of uses
    for (int i = 0; i < s3lengths[0]; i++) {
        if (tlbTable->initPages[i] == pageNumber) {
            if (tlbTable->initUses[i] < 3) {
                tlbTable->initUses[i]++;
            }
            return;
        }
    }
    
    // If we find it in the main queue, increment it's number of uses
    for (int i = 0; i < s3lengths[1]; i++) {
        if (tlbTable->mainPages[i] == pageNumber) {
            if (tlbTable->mainUses[i] < 3) {
                tlbTable->mainUses[i]++;
            }
            return;
        }
    }

    // If we find it in the ghost queue, put it into main with 1 vote
    for (int i = 0; i < s3lengths[2]; i++) {
        if (tlbTable->ghostPages[i] == pageNumber) {
            // First, we need to make room in main
            bool relocatedToMain = false;
            while (!relocatedToMain) {
                // Check if the last entry in main has more than 0 votes
                if (tlbTable->mainUses[s3lengths[1] - 1] > 0) {
                    // Thus, we put it back to the front of main. We need to save its information for reassignment.
                    int lastMainPageNum = tlbTable->mainPages[s3lengths[1] - 1];
                    int lastMainFrameNum = tlbTable->mainFrames[s3lengths[1] - 1];
                    int lastMainUses = tlbTable->mainUses[s3lengths[1] - 1] - 1;
                    // Move everything else up a spot in the queue
                    for (int j = s3lengths[1] - 1; j > 0; j--) {
                        tlbTable->mainPages[j] = tlbTable->mainPages[j - 1];
                        tlbTable->mainFrames[j] = tlbTable->mainFrames[j - 1]; 
                        tlbTable->mainUses[j] = tlbTable->mainUses[j - 1];    
                    }
                    // Put the last entry back at the front, with 1 less use
                    tlbTable->mainPages[0] = lastMainPageNum;
                    tlbTable->mainFrames[0] = lastMainFrameNum;
                    tlbTable->mainUses[0] = lastMainUses;
                }
                // Else, put the last entry in main to the front of init
                // This makes room in main for the entry we found in ghost
                else {

                    // Get the last entry in main
                    int lastMainPageNum = tlbTable->mainPages[s3lengths[1] - 1];
                    int lastMainFrameNum = tlbTable->mainFrames[s3lengths[1] - 1];

                    // Slide everything up in main
                    for (int j = s3lengths[1] - 1; j > 0; j--) {
                        tlbTable->mainPages[j] = tlbTable->mainPages[j - 1];
                        tlbTable->mainFrames[j] = tlbTable->mainFrames[j - 1]; 
                        tlbTable->mainUses[j] = tlbTable->mainUses[j - 1];    
                    }
                    
                    // Put the entry we found in ghost back to the front of main
                    tlbTable->mainPages[0] = tlbTable->ghostPages[i];
                    tlbTable->mainFrames[0] = tlbTable->ghostFrames[i];
                    tlbTable->mainUses[0] = 1;
                    relocatedToMain = true;

                    // Now that an entry from the ghost queue was removed, adjust it accordingly
                    for (int k = i; k > 0; k--) {
                        tlbTable->ghostPages[k] = tlbTable->ghostPages[k - 1];
                        tlbTable->ghostFrames[k] = tlbTable->ghostFrames[k - 1];
                    }
                    // Put the entry we evicted from main at the front of the ghost queue
                    tlbTable->ghostPages[0] = lastMainPageNum;
                    tlbTable->ghostFrames[0] = lastMainFrameNum;
                }
            }

            // I don't think any of this code is accurate
            /*
            // Now slide the ghost queue back so we don't have any duplicates
            // If we're already at the last spot in the ghost queue, we don't have to loop thru it
            if (i == s3lengths[2] - 1) {
                tlbTable->ghostPages[i] = -1;
                tlbTable->ghostFrames[i] = -1;
            }
            // Else, we have to loop thru and slide everything back
            else {
                for (int k = i; k < s3lengths[2] - 1; k++) {
                    tlbTable->ghostPages[k] = tlbTable->ghostPages[k + 1];
                    tlbTable->ghostFrames[k] = tlbTable->ghostFrames[k + 1];     
                }
                // Set the last spot in the ghost to empty again
                tlbTable->ghostPages[s3lengths[2] - 1] = -1;
                tlbTable->ghostFrames[s3lengths[2] - 1] = -1;
            }
            */
            return;
        }
    }
    
    // If we didn't find it, add it to init
    // If we used the last entry in init, move it to main
    if (tlbTable->initUses[s3lengths[0] - 1] > 0) {
        bool lastInitToMain = false;
        while (!lastInitToMain) {
            // Check if the last entry in main has more than 0 votes
            if (tlbTable->mainUses[s3lengths[1] - 1] > 0) {
                // Thus, we put it back to the front of main. We need to save its information for reassignment.
                int lastMainPageNum = tlbTable->mainPages[s3lengths[1] - 1];
                int lastMainFrameNum = tlbTable->mainFrames[s3lengths[1] - 1];
                // Subtract 1 from it's uses, if all the items in main have at least 1 use, we don't want an infinite loop!
                int lastMainUses = tlbTable->mainUses[s3lengths[1] - 1] - 1;
                // Move everything else up a spot in the queue
                for (int j = s3lengths[1] - 1; j > 0; j--) {
                    tlbTable->mainPages[j] = tlbTable->mainPages[j - 1];
                    tlbTable->mainFrames[j] = tlbTable->mainFrames[j - 1]; 
                    tlbTable->mainUses[j] = tlbTable->mainUses[j - 1];    
                }
                // Put the last entry back at the front, with 1 less use
                tlbTable->mainPages[0] = lastMainPageNum;
                tlbTable->mainFrames[0] = lastMainFrameNum;
                tlbTable->mainUses[0] = lastMainUses;
            }
            else {
                // We aren't recycling the last entry in main, so move it to ghost
                for (int i = s3lengths[2] - 1; i > 0; i--) {
                    tlbTable->ghostPages[i] = tlbTable->ghostPages[i - 1];
                    tlbTable->ghostFrames[i] = tlbTable->ghostFrames[i - 1];
                }
                tlbTable->ghostPages[0] = tlbTable->mainPages[s3lengths[1] - 1];
                tlbTable->ghostFrames[0] = tlbTable->mainFrames[s3lengths[1] - 1];
                // Move everything in the main queue up
                for (int j = s3lengths[1] - 1; j > 0; j--) {
                    tlbTable->mainPages[j] = tlbTable->mainPages[j - 1];
                    tlbTable->mainFrames[j] = tlbTable->mainFrames[j - 1]; 
                    tlbTable->mainUses[j] = tlbTable->mainUses[j - 1];    
                }
                // Put the last entry in init at the beginning of main
                tlbTable->mainPages[0] = tlbTable->initPages[s3lengths[0] - 1];
                tlbTable->mainFrames[0] = tlbTable->initFrames[s3lengths[0] - 1];
                tlbTable->mainUses[0] = tlbTable->initUses[s3lengths[0] - 1];
                lastInitToMain = true;
            }
        }
    }
    // If we didn't use the last entry in init, move it to ghost
    else {
        for (int i = s3lengths[2] - 1; i > 0; i--) {
            tlbTable->ghostPages[i] = tlbTable->ghostPages[i - 1];
            tlbTable->ghostFrames[i] = tlbTable->ghostFrames[i - 1];
        }
        tlbTable->ghostPages[0] = tlbTable->initPages[s3lengths[0] - 1];
        tlbTable->ghostFrames[0] = tlbTable->initFrames[s3lengths[0] - 1];
    }

    // Now slide everything in init up
    for (int i = s3lengths[0] - 1; i > 0; i--) {
        tlbTable->initPages[i] = tlbTable->initPages[i - 1];
        tlbTable->initFrames[i] = tlbTable->initFrames[i - 1];
        tlbTable->initUses[i] = tlbTable->initUses[i - 1];
    }
    // Finally, put the new entry at the front of init
    tlbTable->initPages[0] = pageNumber;
    tlbTable->initFrames[0] = frameNumber;
    tlbTable->initUses[0] = 0;
    return;
}


void tlbSIEVEinsert(int pageNumber, int frameNumber)
{
    // SIEVE
    //
    // This algorithm is a variation of FIFO
    // Logically, it works the same, except each address translation in the queue has a **POINTER** that keeps track of whether we reused it.
    // When it's time to pop an address translation to make room for a new one, we only pop ones that weren't reused.
    // 
    // In theory, we are improving on FIFO by avoiding the removal of commonly used address translations.

    // If it's already in the TLB, return
    for (int i = 0; i < nextTLBentry; i++) {
        if (tlbTable->pageNums[i] == pageNumber) {
            // Set the "used-bit" corresponding to that entry equal to 1
            tlbTable->pointers[i] = 1;
            return;
        }
    }

    if (nextTLBentry < TLB_SIZE) {  // IF TLB Buffer has open positions
        for (int i = nextTLBentry; i > 0; i--) {
            tlbTable->pageNums[i] = tlbTable->pageNums[i - 1];
            tlbTable->frameNums[i] = tlbTable->frameNums[i - 1];
            tlbTable->pointers[i] = tlbTable->pointers[i - 1];
        }
        tlbTable->pageNums[0] = pageNumber;    // insert the page and frame to the start
        tlbTable->frameNums[0] = frameNumber;
        tlbTable->pointers[0] = 0;
        nextTLBentry++;
        return;
    }

    // No room in TLB Buffer
    for (int count = 0; count <= TLB_SIZE; count++) {
        if (tlbTable->pointers[hand] == 0) {
            for(int i = hand; i > 0; i--){
                tlbTable->pageNums[i] = tlbTable->pageNums[i - 1];
                tlbTable->frameNums[i] = tlbTable->frameNums[i - 1];
                tlbTable->pointers[i] = tlbTable->pointers[i - 1];
            }
            tlbTable->pageNums[0] = pageNumber;
            tlbTable->frameNums[0] = frameNumber;
            tlbTable->pointers[0] = 0;
            if(hand == 0){
                hand = TLB_SIZE - 1;
            }
            break;
        }
        else {
            // Set the pointer to 0, as entries are only protected for one loop-around at a time
            tlbTable->pointers[hand] = 0;
            if (hand == 0) {
                hand = TLB_SIZE - 1;
            }
            else {
                hand--;
            }
        }
    }
    return;
}


void tlb2layerFIFOinsert(int pageNumber, int frameNumber) {
    // look for it on the second level
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlbTable->secondLevelPages[i] == pageNumber) {
            return;
        }
    }
    
    // look for it on the first level
    for (int i = 0; i < TLB_SIZE; i++) {
        // if we find it, promote it to the second level
        if (tlbTable->firstLevelPages[i] == pageNumber) {
            // save the last entry on the second level for later
            int lastPageNum = tlbTable->secondLevelPages[TLB_SIZE - 1];
            int lastFrameNum = tlbTable->secondLevelFrames[TLB_SIZE - 1];
            // increment the second level queue
            for (int j = TLB_SIZE - 1; j > 0; j--) {
                tlbTable->secondLevelPages[j] = tlbTable->secondLevelPages[j - 1];
                tlbTable->secondLevelFrames[j] = tlbTable->secondLevelFrames[j - 1];
            }
            // put our entry at the beginning of the second queue
            tlbTable->secondLevelPages[0] = pageNumber;
            tlbTable->secondLevelFrames[0] = frameNumber;

            // increment the first level queue
            for (int j = i; j > 0; j--) {
                tlbTable->firstLevelPages[j] = tlbTable->firstLevelPages[j - 1];
                tlbTable->firstLevelFrames[j] = tlbTable->firstLevelFrames[j - 1];
            }

            // put the entry we kicked from the end of the second queue back to the beginning of the first
            tlbTable->firstLevelPages[0] = lastPageNum;
            tlbTable->firstLevelFrames[0] = lastFrameNum;

            return;
        }
    }

    // TLB miss, so just increment the first queue
    for (int j = TLB_SIZE - 1; j > 0; j--) {
        tlbTable->firstLevelPages[j] = tlbTable->firstLevelPages[j - 1];
        tlbTable->firstLevelFrames[j] = tlbTable->firstLevelFrames[j - 1];
    }
    tlbTable->firstLevelPages[0] = pageNumber;
    tlbTable->firstLevelFrames[0] = frameNumber;

    return;
}


void tlbRandomInsert(int pageNumber, int frameNumber) {
    // first fill the TLB
    if (tlbTable->pageNums[TLB_SIZE - 1] == -1) {
        tlbTable->pageNums[nextTLBentry] = pageNumber;
        tlbTable->frameNums[nextTLBentry] = frameNumber;
        return;
    }

    // then randomly replace
    int random_index = rand() % TLB_SIZE;
    tlbTable->pageNums[random_index] = pageNumber;
    tlbTable->frameNums[random_index] = frameNumber;
    return;
}


// Finds the oldest entry in TLB and returns the replacement Index
int getOldestEntry(int tlbSize) {
  int i, max, index;

  max = tlbTable->entryAges[0];
  index = 0;

  for (i = 1; i < tlbSize; i++) {
    if (tlbTable->entryAges[i] > max) {
       index = i;
       max = tlbTable->entryAges[i];
    }
  }
  return index;
}

// Just computes the average time complexity of accessing the backing store
double getAvgTimeInBackingStore() {
    double temp = (double) cpu_time_used / (double) functionCallCount;
    return temp * 1000000;
}
