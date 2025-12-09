# Build everything: shared library + runme program
all: liballocator.so runme

# Build the shared library
liballocator.so: allocator.o
	gcc -shared -o liballocator.so allocator.o

# Compile allocator.c into allocator.o
allocator.o: allocator.c allocator.h
	gcc -Wall -Wextra -std=c11 -fPIC -c allocator.c -o allocator.o

# Build the runme executable
runme: runme.c allocator.h liballocator.so
	gcc -Wall -Wextra -std=c11 runme.c -L. -lallocator -Wl,-rpath,. -o runme

# Run test program
test: all
	./runme

# Clean all build files
clean:
	rm -f *.o liballocator.so runme
