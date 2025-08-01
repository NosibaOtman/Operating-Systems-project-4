//#include "VirtualMemory.h"
#include "PhysicalMemory.h"


void UpdateEvicted(uint64_t parent, uint64_t evict, uint64_t frameIndexToEvict, uint64_t pageNumber);

uint64_t cyclicDistance(uint64_t a, uint64_t b){
    if((a - b)>>63 == 0){
        if(a - b > NUM_PAGES - (a - b)){
            return NUM_PAGES - (a - b);
        }
        return a-b;
    }
    if(b - a> NUM_PAGES - (b - a)){
        return NUM_PAGES - (b - a);
    }
    return b-a;
}

uint64_t combineAddressAndOffset(uint64_t physicalAddress, uint64_t offset) {
    return (physicalAddress << (uint64_t) OFFSET_WIDTH) | offset;
}

void WriteZeros(uint64_t address){
    for(int i = 0; i < PAGE_SIZE; i ++){
        PMwrite(address + i, 0);
    }
}


/**
 *
 * @param nodeAddress the root address
 * @param parentAddress the parent (parent of the root is 0)
 * @param notThisAddress the address that we should not evict
 * @param virtualPageNumber the virtual page number for calculating the distance
 * @param pSize the width in bits of the address of a single depth
 * @param depth the depth we reached started at depth 0 for the root
 * @param addressToEvict
 * @param maxDistance
 * @param pageSwappedIn
 * @return the address of the evicted node, -1 on failure
 */
int EvictFrame(uint64_t nodeAddress, uint64_t parentAddress, uint64_t notThisAddress, uint64_t virtualPageNumber, int pSize,
               int depth, uint64_t *addressToEvict, uint64_t *maxDistance, uint64_t pageSwappedIn, uint64_t *evictedParent,
               uint64_t *frameIndexToEvict, int index, uint64_t *pInt) {
//    if(notThisAddress == nodeAddress || maxDistance == nullptr || pInt == nullptr){
//        return 0;
//    }
    if( maxDistance == nullptr || pInt == nullptr){
        return 0;
    }
    uint64_t virtualPNLocal;
    //  stop condition
    if(depth >= TABLES_DEPTH){
        uint64_t pageNumber = virtualPageNumber&(((uint64_t)1LL<<(uint64_t)(VIRTUAL_ADDRESS_WIDTH-pSize))-1);;
        if(*maxDistance < cyclicDistance(pageSwappedIn, pageNumber)){
            *maxDistance = cyclicDistance(pageSwappedIn, pageNumber);
            *addressToEvict = nodeAddress;
            *evictedParent = parentAddress;
            *frameIndexToEvict = index;
            *pInt = pageNumber;
        }
        return 0;

    }

    for(uint64_t i = 0; i < PAGE_SIZE; i++){
        word_t value;
        PMread(nodeAddress * PAGE_SIZE + i, &value);
        if(value == 0){continue;}
        virtualPNLocal = ((virtualPageNumber<<(uint64_t)(pSize)) | (uint64_t)i);
        EvictFrame(value, nodeAddress, notThisAddress, virtualPNLocal, pSize,
                   depth + 1, addressToEvict, maxDistance, pageSwappedIn, evictedParent, frameIndexToEvict, i,
                   pInt);
    }

    return 0;
}

/**
 * this function searches the table tree for unusedFrame, as required in the exercise
 * @param nodeAddress the root address of the tree,
 * @param maxFrameIndex the place to save the maxFramesUsed frames, the function returns -1 if it is bigger than the
 *                      physical number of frames
 * @param found this bool set to true when we find the first unused frame that is set to all zeros
 * @param parentAddress the address of the parent of the current node
 * @param notThisAddress the address that is used although can seem otherwise during the search
 * @param virtualPageNumber the number of the current page (for calculating the min distance)
 * @param pSize the size in bits of each depth in the address
 * @param depth the current depth in the tree
 * @return 0 if the max used frame is found and saved to maxFrameIndex and -1 when there is no unused frame
 */
int returnUnusedFrame(uint64_t nodeAddress, word_t* maxFrameIndex, bool* found, uint64_t parentAddress,
                      uint64_t notThisAddress, int pSize, int depth){
    if(depth == TABLES_DEPTH){
        return 0;
    }
    bool allZeros = true;
    if(found == nullptr){return -1;}
    if(*found){return 0;}
    for(int i = 0; i < PAGE_SIZE; i++){
        if(*found){return 0;}
        word_t value;
        PMread(nodeAddress + i, &value);
        if(value == 0){continue;}
        allZeros = false;
        if(*maxFrameIndex <= value){*maxFrameIndex = value;}
        returnUnusedFrame(value * PAGE_SIZE, maxFrameIndex, found, nodeAddress + i, notThisAddress, pSize, depth + 1);}
    if(allZeros){
        if(*maxFrameIndex != 0 && nodeAddress != notThisAddress){
            *maxFrameIndex = nodeAddress/PAGE_SIZE;
            PMwrite(parentAddress, 0);
            *found = true;
            return 0;
        }
    }
    if(*maxFrameIndex + 1 >= NUM_FRAMES){
        *found = false;
        return -1;
    }
    return 0;
}


/**
 * travel along the tree and return the number of the first unused frames
 * @return -1 on failure
 *          on success returns the address of the first empty frame
 */
uint64_t SearchForUnusedFrame(uint64_t notThisAddress, int pSize, uint64_t pageSwappedIn){
    word_t maxFrameIndex;
    uint64_t maxDistance;
    uint64_t pageNumber;
    uint64_t  addressToEvict;
    uint64_t evictParent;
    uint64_t frameIndexToEvict;
    bool found;
    maxDistance = 0;
    int ret = returnUnusedFrame(0, &maxFrameIndex, &found, 0, notThisAddress, pSize,0);
    if(ret == 0 && !found){
        return (maxFrameIndex + 1) * PAGE_SIZE;
    }
    else if(found){
        return (maxFrameIndex) * PAGE_SIZE;

    }
    else{
        EvictFrame(0, 0, notThisAddress, 0xFFFFFFFFFFFFFFFF, pSize, 0, &addressToEvict, &maxDistance, pageSwappedIn, &evictParent,
                   &frameIndexToEvict, 0, &pageNumber);
        UpdateEvicted(evictParent, addressToEvict, frameIndexToEvict, pageNumber);
        return addressToEvict * PAGE_SIZE;
    }
}

void UpdateEvicted(uint64_t parent, uint64_t evict, uint64_t i, uint64_t pageNumber) {
    PMwrite(parent * PAGE_SIZE + i, 0);
    PMevict(evict, pageNumber);
    WriteZeros(evict * PAGE_SIZE);
}


uint64_t reachPageLayer(uint64_t frameIndex, uint64_t offset, uint64_t virtualAddress, bool restore){

    uint64_t new_address;

    if(restore){
        PMrestore(frameIndex, virtualAddress);

    }
    new_address = combineAddressAndOffset(frameIndex, offset);
//    }
    return new_address;
}



/**
 * this function recurcivly travels over the Page Table until it gets to the last table layer,
 * if a table does not exist (the address returned is 0) it creates it and initializes it's values to 0,
 * @return -1 on failure
 */
uint64_t recurcivlyReachLastTableLayer(uint64_t address, int depth, int pSize, word_t *parentAddressValue,
                                       word_t *layerAddressValue, uint64_t offset,
                                       uint64_t fullVirtualAddress, bool restore)
{
    if(*parentAddressValue == 0 && depth == 0){return -1;}
    if(depth == 0){
        // last call to recurcivlyReachLastTableLayer
        *parentAddressValue = *layerAddressValue;
        return reachPageLayer(*layerAddressValue, offset, fullVirtualAddress, restore);
    }
    uint64_t p = address >> (pSize*(depth-1));
    p = p&((1LL<<pSize) - 1);
    PMread(*parentAddressValue * PAGE_SIZE + p, layerAddressValue);
    restore = false;
    if(*layerAddressValue == 0) {
        // Find an unused frame or evict a page from some frame, write 0 in all of its contents, make sure
        // that we do not evict parentAddress by accident
        uint64_t emptyFrame;
        emptyFrame = SearchForUnusedFrame(*parentAddressValue * PAGE_SIZE, pSize, fullVirtualAddress);
        *layerAddressValue = emptyFrame/PAGE_SIZE;
        PMwrite(*parentAddressValue * PAGE_SIZE + p, (word_t) (emptyFrame/PAGE_SIZE));
        restore = true;
    }
    *parentAddressValue = *layerAddressValue;
    return recurcivlyReachLastTableLayer(address, depth - 1, pSize, layerAddressValue, parentAddressValue, offset,
                                         fullVirtualAddress, restore);
}

uint64_t PhysicalAddress(uint64_t virtualAddress){
    uint64_t offset = (1LL << (OFFSET_WIDTH)) - 1;
    offset &= virtualAddress;
    int pSize = (VIRTUAL_ADDRESS_WIDTH - OFFSET_WIDTH)/TABLES_DEPTH;
    word_t parentAddressValue = 0;
    word_t layerAddressValue = 0;
    return recurcivlyReachLastTableLayer(virtualAddress >> (uint64_t) OFFSET_WIDTH, TABLES_DEPTH, pSize, &parentAddressValue,
                                         &layerAddressValue, offset, virtualAddress >> (uint64_t) OFFSET_WIDTH, true);

}

void VMinitialize() {
    WriteZeros(0);
}

/* Writes a word to the given virtual address.
 *
 * returns 1 on success.
 * returns 0 on failure (if the address cannot be mapped to a physical
 * address for any reason)
 */
int VMread(uint64_t virtualAddress, word_t *value) {
    if(virtualAddress >= VIRTUAL_MEMORY_SIZE){return 0;}
    uint64_t physicalAddress = PhysicalAddress(virtualAddress);
    if(physicalAddress == 0){return 0;}
    PMread(physicalAddress, value);
    return 1;
}

/* Reads a word from the given virtual address
 * and puts its content in *value.
 *
 * returns 1 on success.
 * returns 0 on failure (if the address cannot be mapped to a physical
 * address for any reason)
 */
int VMwrite(uint64_t virtualAddress, word_t value) {
    if(virtualAddress >= VIRTUAL_MEMORY_SIZE){return 0;}
    uint64_t physicalAddress = PhysicalAddress(virtualAddress);
    if(physicalAddress == 0){return 0;}
    PMwrite(physicalAddress, value);
    return 1;
}