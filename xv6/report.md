Implementation Summary
System Call: getreadcount

    Introduced a new syscall getreadcount to track and return the total number of bytes read by the read() system call since boot.

    Modified syscall.h, syscall.c, user.h, usys.pl, and implemented the kernel handler in sysproc.c.

    Updated sys_read in sysfile.c to increment a global total_read_bytes counter on each read, with logic to handle integer overflow by wrapping to zero.

    Created user program getreadcount.c to demonstrate and test correct syscall increments before and after reading a file.

New Schedulers: FCFS and CFS

    Modified the build system and code to accept a compile-time SCHEDULER macro, enabling flexible selection of Round Robin, FCFS, or CFS scheduling.

    Extended struct proc in proc.h with scheduling-related fields:

        ctime: process creation time (for FCFS).

        nice, weight, and vruntime: used by CFS for fair scheduling.

    Modified allocproc() in proc.c to initialize all relevant scheduling fields.

    Implemented FCFS scheduler in scheduler() by choosing the process with the earliest ctime and running it to completion without preemption.

    Implemented CFS:

        Picks process with the smallest vruntime.

        Calculates dynamic time slices based on target latency and number of runnable processes (min 3 ticks).

        Updates each process’s vruntime using a weight derived from the nice value.

        Added detailed pre-scheduling logs and process information for traceability (cprintf in scheduler()).

        Added forced process yield after its time slice in trap.c.

    Modified procdump() to display ctime and vruntime for better debugging and verification.

User Programs for Testing & Analysis

    Added hello.c and getreadcount.c for basic syscall testing.

    Added fctest.c and stest.c to spawn various workloads (CPU-bound and IO-bound) for scheduler fairness and behavior observation.

    Added cfs.c to test priority effects under the CFS scheduler.

Makefile & Build

    Updated Makefile to register and build all new test programs and pass the SCHEDULER macro for flexible policy selection.

Brief Explanation of Implementation Choices

    getreadcount syscall: Precisely measures cumulative I/O activity per the requirements, and its overflow handling ensures correctness for system uptime.

    FCFS scheduler: Simple, non-preemptive; ensures starvation-free, ordered execution based on process arrival time.

    CFS scheduler: Closely follows Linux’s fair scheduling model with niceness-derived weights, dynamic time slices, and virtual runtime accounting for equitable CPU distribution. Preemptive enforcement via trap.c ensures fairness even for long-running processes. Logging allows clear visibility of scheduling fairness and system state during testing.

