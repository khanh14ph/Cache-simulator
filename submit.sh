#!/bin/bash
#SBATCH --job-name=job-info
#SBATCH --account=mpcs52018
#SBATCH --partition=caslake
#SBATCH --time=06:00:00
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=1
#SBATCH --output=/scratch/midway3/khanhnd/Advanced_architecture/project-1-spring-2026-khanh14ph/slurm/%j.%N.stdout
#SBATCH --error=/scratch/midway3/khanhnd/Advanced_architecture/project-1-spring-2026-khanh14ph/slurm/%j.%N.stderr
#SBATCH --chdir=/scratch/midway3/khanhnd/Advanced_architecture/project-1-spring-2026-khanh14ph/

g++ cache_sim.cpp -o main -O3
# ways=(1 2 4 8 16 1024)

# for n in "${ways[@]}"
# do
#     echo "Testing ${n}-way associativity"
#     ./main -n $n
#     echo "--------------------------"
# done

# block_sizes=(8 16 32 64 128 256 512 1024)

# for n in "${block_sizes[@]}"
# do
#     echo "Testing ${n}-byte block size"
#     ./main -b $n
#     echo "--------------------------"
# done

# cache_sizes=(4096 8192 16384 32768 65536 131072 262144 524288)
# for n in "${cache_sizes[@]}"
# do
#     echo "Testing ${n}-byte cache size"
#     ./main -c $n
#     echo "--------------------------"
# done

# dimensions=(480 512)
# for n in "${dimensions[@]}"
# do
#     echo "Testing dimension ${n}"
#     echo "mxm"
#     ./main -a mxm -d $n -f 32 -n 1024
#     echo "--------------------------"
#     echo "mxm_block"
#     ./main -a mxm_block -d $n -f 32 -n 1024
#     echo "--------------------------"
# done

# dimensions=(488)
# for n in "${dimensions[@]}"
# do
#     echo "Testing dimension ${n}"
#     echo "mxm"
#     ./main -a mxm -d $n -f 8 -n 1024
#     echo "--------------------------"
#     echo "mxm_block"
#     ./main -a mxm_block -d $n -f 8 -n 1024
#     echo "--------------------------"
# done
g++ cache_sim.cpp -o main -O3
./main -c 32768 -n 8
./main -c 32768 -n 8 -l

