all:
	g++ cache-sim.cpp -o cache-sim -O3

clean:
	rm -f cache-sim