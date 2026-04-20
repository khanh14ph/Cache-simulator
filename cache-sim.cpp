#include <iostream>
#include <vector>
#include <cmath>
#include <unistd.h> 

class Address {
private:
    int address; 

public:
    Address(int addr) : address(addr) {}

    int getRawAddress(){
        return address;
    }
    int getTag(int offsetBits, int indexBits) {
        return address >> (offsetBits + indexBits);
    }

    int getIndex(int offsetBits, int indexBits) {;
        return (address >> offsetBits) & ((1 << indexBits) - 1);
    }

    int getOffset(int offsetBits) {
        return address & ((1 << offsetBits) - 1);
    }
};

class DataBlock {
public:
    int size;
    std::vector<double> data;

    DataBlock(int s) : size(s) {
        data.resize(size, 0.0);
    }
};

class MemoryComponent {
public:
    virtual DataBlock getBlock(Address addr, bool isWrite) = 0;
    virtual void setBlock(Address addr, DataBlock block, bool apply_lower) = 0;
    virtual ~MemoryComponent() = default; 
};


class Ram : public MemoryComponent {
private:
    int numBlocks;
    std::vector<DataBlock> data;
    int blockSize;
public:
    int ramAccessCount=0;
    Ram(int blocks, DataBlock block) : numBlocks(blocks), blockSize(block.size * sizeof(double)){
       data.resize(numBlocks, block);
    }

    DataBlock getBlock(Address addr, bool isWrite = false) {
        ramAccessCount++;
        int blockIndex = addr.getRawAddress() / blockSize;
        return data[blockIndex];
    }

    void setBlock(Address addr, DataBlock value, bool apply_lower = false) {
        ramAccessCount++;
        int blockIndex = addr.getRawAddress()/blockSize;
        data[blockIndex]=value;
    }
};



class Cache: public MemoryComponent {
private:
    int numSets;
    int blocksPerSet;
    int blockSize;
    int offsetBits;
    int indexBits;
    int tagBits;
    
    MemoryComponent* lowerLevel; 
    MemoryComponent* higherLevel;
    MemoryComponent& ram; 
    std::string replacementPolicy;
    std::vector<std::vector<int>> lruCounters;
    std::vector<std::vector<int>> fifoCounters;
    std::vector<std::vector<DataBlock>> blocks;
    std::vector<std::vector<int>> tags;
    std::vector<std::vector<int>> validBits;

public:
    int hitReadCount = 0;
    int hitWriteCount = 0;
    int missReadCount = 0;
    int missWriteCount = 0;

    Cache(int sets, int blocksPerSet, int blockSize, Ram& ram, std::string policy) : numSets(sets), blocksPerSet(blocksPerSet), blockSize(blockSize), ram(ram), replacementPolicy(policy) {
        lowerLevel = nullptr;
        higherLevel = nullptr;
        blocks.resize(sets);
        tags.resize(sets);
        validBits.resize(sets); 
        lruCounters.resize(sets);
        fifoCounters.resize(sets);
        offsetBits = std::log2(blockSize);
        indexBits = std::log2(sets);
        tagBits = 32 - offsetBits - indexBits;

        for (int i=0; i<sets; i++){
            tags[i].resize(blocksPerSet, -1); // Initialize tags to -1 (indicating empty)
            blocks[i].resize(blocksPerSet, DataBlock(blockSize));
            validBits[i].resize(blocksPerSet, 0); // Initialize valid bits to 0 (indicating invalid)
            lruCounters[i].resize(blocksPerSet, 0); // Initialize LRU counters
            fifoCounters[i].resize(blocksPerSet, 0); // Initialize FIFO counters
        }
    }

    void setLowerLevel(MemoryComponent* lower) {
        lowerLevel = lower;
    }

    void setHigherLevel(MemoryComponent* higher) {
        higherLevel = higher;
    }

    double getDouble(Address addr) {
        DataBlock block = getBlock(addr, false);
        int offset = addr.getOffset(offsetBits);
        double result_double = block.data[offset/sizeof(double)];

        return result_double;
    }

    void setDouble(Address addr, double value) {
        // 1. Fetch the block (This resolves hits/misses and allocates the block into cache)
        DataBlock block = getBlock(addr, true); 
        
        // 2. Modify the specific double value inside the block
        int offset = addr.getOffset(offsetBits);
        block.data[offset / sizeof(double)] = value;
        
        // 3. Write the modified block back to cache and propagate to lower levels
        setBlock(addr, block, true);
    }

    DataBlock getBlock(Address addr, bool isWrite = false) override {
        int target_set_index = addr.getIndex(offsetBits, indexBits);
        int target_tag = addr.getTag(offsetBits, indexBits);

        // 1. Check for a Cache Hit
        for (int i = 0; i < blocksPerSet; i++) {
            if (validBits[target_set_index][i] == 1 && tags[target_set_index][i] == target_tag) {
                // Cache Hit
                if (isWrite) hitWriteCount++;
                else hitReadCount++;

                // Update LRU on hit
                if (replacementPolicy == "LRU") {
                    int current_lru = lruCounters[target_set_index][i];
                    lruCounters[target_set_index][i] = 0;
                    for (int j = 0; j < blocksPerSet; j++) {
                        // Only age blocks that were accessed more recently than our hit
                        if (j != i && validBits[target_set_index][j] == 1 && lruCounters[target_set_index][j] < current_lru) {
                            lruCounters[target_set_index][j]++;
                        }
                    }
                }

                return blocks[target_set_index][i];
            }
        }

        // 2. Cache Miss
        if (isWrite) missWriteCount++;
        else missReadCount++;

        DataBlock fetched_block = lowerLevel->getBlock(addr, false);

        setBlock(addr, fetched_block, false);
        
        return fetched_block;
    }

    void setBlock(Address addr, DataBlock block, bool apply_lower = false) override {
        int target_set_index = addr.getIndex(offsetBits, indexBits);
        int target_tag = addr.getTag(offsetBits, indexBits);
        int target_block_index = -1;
        bool is_new_insertion = false;

        // Check if the block is already in the cache (Hit)
        for (int i = 0; i < blocksPerSet; i++) {
            if (validBits[target_set_index][i] == 1 && tags[target_set_index][i] == target_tag) {
                target_block_index = i;
                break;
            }
        }

        if (apply_lower && higherLevel != nullptr) {
            if (target_block_index != -1) {
                hitWriteCount++;
            } else {
                missWriteCount++;
            }
        }

        // Write-through to lower level if requested
        if (lowerLevel != nullptr && apply_lower) {
            lowerLevel->setBlock(addr, block, apply_lower);
        }

        // If it's a miss, find a slot (empty or evict)
        if (target_block_index == -1) {
            is_new_insertion = true;
            
            // Look for an invalid (empty) slot first
            for (int i = 0; i < blocksPerSet; i++) {
                if (validBits[target_set_index][i] == 0) {
                    target_block_index = i;
                    break;
                }
            }

            // If the set is full, apply the replacement policy
            if (target_block_index == -1) {
                if (replacementPolicy == "LRU") {
                    target_block_index = 0;
                    for (int i = 1; i < blocksPerSet; i++) {
                        if (lruCounters[target_set_index][i] > lruCounters[target_set_index][target_block_index]) {
                            target_block_index = i;
                        }
                    }
                } else if (replacementPolicy == "Random") {
                    target_block_index = rand() % blocksPerSet;
                } else if (replacementPolicy == "FIFO") {
                    target_block_index = 0;
                    for (int i = 1; i < blocksPerSet; i++) {
                        if (fifoCounters[target_set_index][i] > fifoCounters[target_set_index][target_block_index]) {
                            target_block_index = i;
                        }
                    }
                }
            }
        }

        // Update the cache arrays directly
        blocks[target_set_index][target_block_index] = block;
        tags[target_set_index][target_block_index] = target_tag;
        validBits[target_set_index][target_block_index] = 1;

        // Update Replacement Counters
        if (replacementPolicy == "LRU") {
            int current_lru = lruCounters[target_set_index][target_block_index];
            lruCounters[target_set_index][target_block_index] = 0;
            for (int j = 0; j < blocksPerSet; j++) {
                if (j != target_block_index && validBits[target_set_index][j] == 1) {
                    // Age others if it's a new block, or if they were more recently used
                    if (is_new_insertion || lruCounters[target_set_index][j] < current_lru) {
                        lruCounters[target_set_index][j]++;
                    }
                }
            }
        } else if (replacementPolicy == "FIFO" && is_new_insertion) {
            fifoCounters[target_set_index][target_block_index] = 0;
            for (int j = 0; j < blocksPerSet; j++) {
                if (j != target_block_index && validBits[target_set_index][j] == 1) {
                    fifoCounters[target_set_index][j]++;
                }
            }
        }
    }

    int lruUpdate(int target_set_index, Address addr, int target_tag) {
        int lru_index=0;
        for (int i=1;i<blocksPerSet;i++){
            if (lruCounters[target_set_index][i]>lruCounters[target_set_index][lru_index]){
                lru_index=i;
            }
        }
        tags[target_set_index][lru_index]=target_tag;
        return lru_index;
    }

    int randomUpdate(int target_set_index, Address addr, int target_tag) {
        int random_index=rand()%blocksPerSet;
        tags[target_set_index][random_index]=target_tag;
        return random_index;
    }

    int fifoUpdate(int target_set_index, Address addr, int target_tag) {
        int fifo_index=0;
        for (int i=1;i<blocksPerSet;i++){
            if (fifoCounters[target_set_index][i]>fifoCounters[target_set_index][fifo_index]){
                fifo_index=i;
            }
        }
        tags[target_set_index][fifo_index]=target_tag;
        fifoCounters[target_set_index][fifo_index]=0;
        for (int j=0;j<blocksPerSet;j++){
            if (j!=fifo_index){
                fifoCounters[target_set_index][j]++;
            }
        }
        return fifo_index;
    }
};

class Cpu {
private:
    Cache& cache; 
   

public:
    int instructionCount=0;
    Cpu(Cache& c) : cache(c) {}

    double loadDouble(Address addr) {
        instructionCount++;
        return cache.getDouble(addr);
    }

    void storeDouble(Address addr, double value) {
        instructionCount++;
        cache.setDouble(addr, value);
    }

    double addDouble(double value1, double value2) {
        instructionCount++;
        return value1 + value2;
    }

    double multDouble(double value1, double value2) {
        instructionCount++;
        return value1 * value2;
    }
};
void runDaxpy(Cpu& cpu, int dimension) {
    int sz = 8; 
    int startA = 0;        
    int startB = dimension * sz;    
    int startC = 2 * dimension * sz;

    // Initialize vectors
    for (int i = 0; i < dimension; i++) {
        cpu.storeDouble(Address(startA + i * sz), i); 
        cpu.storeDouble(Address(startB + i * sz), 2 * i);
        cpu.storeDouble(Address(startC + i * sz), 0.0);
    }

    // Put D directly into a register (as shown in Figure 2)
    double reg0 = 3.0; 
    
    for (int i = 0; i < dimension; i++) {
        double reg1 = cpu.loadDouble(Address(startA + i * sz));   
        double reg2 = cpu.multDouble(reg0, reg1);                   
        double reg3 = cpu.loadDouble(Address(startB + i * sz)); 
        double reg4 = cpu.addDouble(reg2, reg3);                 
        cpu.storeDouble(Address(startC + i * sz), reg4);         
    }
}

void runMxM(Cpu& cpu, int dimension) {
    int sz = 8; // 8 bytes per double 
    int startA = 0;        // Start address of matrix A
    int startB = dimension * dimension * 8;    // Start address of matrix B (offset by size of A)
    int startC = 2 * dimension * dimension * 8; // Start address of matrix C (offset by size of A and B)
    for (int i = 0; i < dimension*dimension; i++) {
            cpu.storeDouble(Address(startA + i* sz), i); 
            cpu.storeDouble(Address(startB + i* sz), i*2);
            cpu.storeDouble(Address(startC + i * sz), 0.0);
        }
    for (int i = 0; i < dimension; i++) {
        for (int j = 0; j < dimension; j++) {
            double sum = 0.0;
            for (int k = 0; k < dimension; k++) {
                double a_ik = cpu.loadDouble(Address(startA + (i * dimension + k) * sz)); // Load A[i][k]
                double b_kj = cpu.loadDouble(Address(startB + (k * dimension + j) * sz)); // Load B[k][j]
                sum =cpu.addDouble(sum, cpu.multDouble(a_ik, b_kj)); // sum += A[i][k] * B[k][j]
            }
            cpu.storeDouble(Address(startC + (i * dimension + j) * sz), sum); // Store result in C[i][j]
        }
    }
}

void runMxMTiled(Cpu& cpu, int dimension, int tileSize) {
    int sz = 8; // 8 bytes per double 
    int startA = 0;        // Start address of matrix A
    int startB = dimension * dimension * 8;    // Start address of matrix B (offset by size of A)
    int startC = 2 * dimension * dimension * 8; // Start address of matrix C (offset by size of A and B)
    for (int i = 0; i < dimension*dimension; i++) {
            cpu.storeDouble(Address(startA + i* sz), i); 
            cpu.storeDouble(Address(startB + i* sz), i*2);
            cpu.storeDouble(Address(startC + i * sz), 0.0);
        }
    for (int ii = 0; ii < dimension; ii += tileSize) {
        for (int jj = 0; jj < dimension; jj += tileSize) {
            for (int kk = 0; kk < dimension; kk += tileSize) {
                for (int i = ii; i < std::min(ii + tileSize, dimension); i++) {
                    for (int j = jj; j < std::min(jj + tileSize, dimension); j++) {
                        double sum = cpu.loadDouble(Address(startC + (i * dimension + j) * sz)); // Load C[i][j]
                        for (int k = kk; k < std::min(kk + tileSize, dimension); k++) {
                            double a_ik = cpu.loadDouble(Address(startA + (i * dimension + k) * sz)); // Load A[i][k]
                            double b_kj = cpu.loadDouble(Address(startB + (k * dimension + j) * sz)); // Load B[k][j]
                            sum = cpu.addDouble(sum, cpu.multDouble(a_ik, b_kj)); // sum += A[i][k] * B[k][j]
                        }
                        cpu.storeDouble(Address(startC + (i * dimension + j) * sz), sum); // Store result in C[i][j]
                    }
                }
            }
        }
    }
}
int main(int argc, char* argv[]) {
    int cache_size = 65536;      // -c
    int block_size = 64;         // -b
    int associativity = 2;       // -n
    std::string replacement_policy = "LRU"; // -r
    std::string algorithm = "mxm_block"; // -a
    int dimension = 480;         // -d
    bool print_solution = false; // -p
    int opt;
    int tile_size = 32;          // -f
    bool use_L2=false;
    while ((opt = getopt(argc, argv, "c:b:n:r:a:d:pf:l")) != -1) {
        switch (opt) {
            case 'c':
                cache_size = std::stoi(optarg);
                break;
            case 'b':
                block_size = std::stoi(optarg);
                break;
            case 'n':
                associativity = std::stoi(optarg);
                break;
            case 'r':
                replacement_policy = optarg;
                break;
            case 'a':
                algorithm = optarg;
                break;
            case 'd':
                dimension = std::stoi(optarg);
                break;
            case 'p':
                print_solution = true;
                break;
            case 'l':
                use_L2 = true;
                break;
            case 'f':
                tile_size= std::stoi(optarg);
                break;
            default:
                std::cerr << "Usage: ./cache-sim [-c size] [-b block] [-n assoc] [-r repl] [-a alg] [-d dim] [-p]\n";
                return 1;
        }
    }
    

    long ram_size_used = 0;
    int raw_size ;
    if (algorithm == "daxpy") {
         raw_size = dimension * 8 * 3;
        
    } else {
         raw_size = dimension * dimension * 8 * 3;
        
    }
    ram_size_used = (raw_size + block_size - 1) / block_size * block_size;
    // Calculate cache geometry
    int total_blocks = cache_size / block_size;
    int num_sets = total_blocks / associativity;

    // Format algorithm name to match the screenshot
    std::string display_algo = algorithm;
    if (algorithm == "mxm_block") display_algo = "blocked mxm";

    std::cout << "INPUTS==================================================" << std::endl;
    std::printf("%-27s %ld bytes\n", "Ram Size =", ram_size_used);
    std::printf("%-27s %d bytes\n", "Cache Size =", cache_size);
    std::printf("%-27s %d bytes\n", "Block Size =", block_size);
    std::printf("%-27s %d\n", "Total Blocks in Cache =", total_blocks);
    std::printf("%-27s %d\n", "Associativity =", associativity);
    std::printf("%-27s %d\n", "Number of Sets =", num_sets);
    std::printf("%-27s %s\n", "Replacement Policy =", replacement_policy.c_str());
    std::printf("%-27s %s\n", "Algorithm =", display_algo.c_str());
    std::printf("%-27s %d\n", "MXM Blocking Factor =", tile_size);
    std::printf("%-27s %d\n", "Matrix or Vector dimension =", dimension);
    DataBlock dataBlock(block_size/sizeof(double));
    Ram ram(1024*1024, dataBlock);
    Cache L1_cache(cache_size/(block_size*associativity), associativity, block_size, ram,replacement_policy);
    Cache L2_cache(131072/(block_size*8), associativity, block_size, ram,replacement_policy);
    if (use_L2){
        std::cout << "Using L2 Cache..." << std::endl;
        
        L1_cache.setLowerLevel(&L2_cache);
        L2_cache.setLowerLevel(&ram);
        L2_cache.setHigherLevel(&L1_cache);
    }
    else {
        L1_cache.setLowerLevel(&ram);
    }
    
    Cpu cpu(L1_cache);



    if (algorithm == "daxpy") {
        std::cout << "Running DAXPY..." << std::endl;
        runDaxpy(cpu, dimension);
        std::cout << "DAXPY Complete." << std::endl;
    } else if (algorithm == "mxm_block") {
        std::cout << "Running MXM Block..." << std::endl;
        runMxMTiled(cpu, dimension, tile_size);
        std::cout << "MXM Block Complete." << std::endl;
    }
    else{
        std::cout << "Running MXM..." << std::endl;
        runMxM(cpu, dimension);
        std::cout << "MXM Complete." << std::endl;
    }
    long totalReadL1 = L1_cache.hitReadCount + L1_cache.missReadCount;
    long totalWriteL1 = L1_cache.hitWriteCount + L1_cache.missWriteCount;
    double readMissRateL1 = (totalReadL1 > 0) ? (double)L1_cache.missReadCount / totalReadL1 * 100.0 : 0.0;
    double writeMissRateL1 = (totalWriteL1 > 0) ? (double)L1_cache.missWriteCount / totalWriteL1 * 100.0 : 0.0;

    std::cout << "RESULTS=================================================" << std::endl;
    std::printf("Instruction count: %-15d\n", cpu.instructionCount);

    std::printf("L1 Cache Statistics============\n" );
    std::printf("Read hits:         %-15d\n", L1_cache.hitReadCount);
    std::printf("Read misses:       %-15d\n", L1_cache.missReadCount);
    std::printf("Read miss rate:    %-5.2f%%\n", readMissRateL1);
    std::printf("Write hits:        %-15d\n", L1_cache.hitWriteCount);
    std::printf("Write misses:      %-15d\n", L1_cache.missWriteCount);
    std::printf("Write miss rate:   %-5.2f%%\n", writeMissRateL1);
    if (use_L2){
        std::cout << "L2 Cache Hits (Read): " << L2_cache.hitReadCount << std::endl;
        std::cout << "L2 Cache Misses (Read): " << L2_cache.missReadCount << std::endl;
        std::cout << "L2 Cache miss rate (Read): " << (double)L2_cache.missReadCount / (L2_cache.hitReadCount + L2_cache.missReadCount) << std::endl;
        std::cout << "L2 Cache Hits (Write): " << L2_cache.hitWriteCount << std::endl;
        std::cout << "L2 Cache Misses (Write): " << L2_cache.missWriteCount << std::endl;
        std::cout << "L2 Cache miss rate (Write): " << (double)L2_cache.missWriteCount / (L2_cache.hitWriteCount + L2_cache.missWriteCount) << std::endl;
    }   
    std::cout << "RAM Accesses: " << ram.ramAccessCount << std::endl;
    if (print_solution) {
        std::cout << "--- Solution ---" << std::endl;
        if (algorithm == "daxpy") {
            int startC = dimension * 8*2; // Start address of vector Y
            for (int i = 0; i < dimension; i++) {
                std::cout << cpu.loadDouble(Address(startC + i * 8)) << " ";
            }
            std::cout << std::endl;
        } else if (algorithm == "mxm" || algorithm == "mxm_block") {
            int startC = 2 * dimension * dimension * 8; // Start address of matrix C
            for (int i = 0; i < dimension; i++) {
                for (int j = 0; j < dimension; j++) {
                    std::cout << cpu.loadDouble(Address(startC + (i * dimension + j) * 8)) << " ";
                }
                std::cout << std::endl;
            }
        }
    }

    return 0;
}