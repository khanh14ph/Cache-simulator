[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/UEkwNnPZ)
# Project 1


How to run:
```
make all
./cache-sim
```

| Flag | Argument | Description | Default |
| :--- | :--- | :--- | :--- |
| -a | string | Algorithm: Choose workload (daxpy, mxm, or mxm_block). | mxm_block |
| -c | int | Cache Size: Total size of the L1 cache in bytes. | 65536 |
| -b | int | Block Size: Size of a single cache line in bytes. | 64 |
| -n | int | Associativity: Blocks per set (e.g., 1 = Direct Mapped). | 2 |
| -r | string | Replacement Policy: Eviction strategy (LRU, FIFO, Random). | LRU |
| -d | int | Dimension: The N value for matrix size or vector length. | 480 |
| -f | int | Blocking Factor: Tile size for the mxm_block algorithm. | 32 |
| -l | none | Enable L2: Flag to add an L2 cache between L1 and RAM. | false |
| -p | none | Print Solution: Flag to output the final data results. | true |# Cache-simulator
# Cache-simulator
