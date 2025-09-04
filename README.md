# Parallel and Concurrent Linked List Lab

This project contains several C implementations of a sorted linked list with different concurrency models:
- `linkedlist_serial.c`: Serial (single-threaded)
- `linkedlist_mutex.c`: Parallel with mutex locking
- `linkedlist_rwClock.c`: Parallel with reader-writer locks

## How to Compile

Open a terminal in the `parallel_and_concurrent/lab_01` directory and run:

### Serial Version
```
gcc -std=c99 linkedlist_serial.c -o linkedlist_serial
```

### Mutex Version
```
gcc -std=c99 -lpthread linkedlist_mutex.c -o linkedlist_mutex
```

### Reader-Writer Lock Version
```
gcc -std=c99 -lpthread linkedlist_rwClock.c -o linkedlist_rwClock
```

## How to Run and Test

### Serial Version
```
./linkedlist_serial <n> <m> <mMember> <mInsert> <mDelete>
```
- `<n>`: Initial number of unique elements
- `<m>`: Total number of operations
- `<mMember>`: Fraction of Member operations
- `<mInsert>`: Fraction of Insert operations
- `<mDelete>`: Fraction of Delete operations

Example:
```
./linkedlist_serial 100 1000 0.3 0.4 0.3
```

### Mutex Version
```
./linkedlist_mutex <threads> <n> <m> <mMember> <mInsert> <mDelete>
```
- `<threads>`: Number of threads
- `<n>`: Initial number of unique elements
- `<m>`: Total number of operations
- `<mMember>`: Fraction of Member operations
- `<mInsert>`: Fraction of Insert operations
- `<mDelete>`: Fraction of Delete operations

Example:
```
./linkedlist_mutex 4 100 1000 0.3 0.4 0.3
```

### Reader-Writer Lock Version
```
./linkedlist_rwClock <threads> <n> <m> <mMember> <mInsert> <mDelete>
```
- Arguments are the same as the mutex version.

Example:
```
./linkedlist_rwClock 4 100 1000 0.3 0.4 0.3
```

## Output
Each program prints the elapsed time (in seconds) for all operations. You can compare the performance of serial and parallel versions by varying the number of threads and operation mix.

---
If you encounter any errors, ensure you have the required development tools installed:
```
sudo apt update
sudo apt install build-essential
```
For parallel versions, the `-lpthread` flag is required for POSIX threads support.
