// Prevents Windows from defining min and max macros.
// This helps avoid conflict with C++ std::min.
#define NOMINMAX

// Main Windows API header.
// It gives access to CreateThread, ResumeThread, SuspendThread,
// WaitForMultipleObjects, CreateEvent, CRITICAL_SECTION, etc.
#include <windows.h>

// Used for min()
#include <algorithm>

// Used for cout, cerr, endl
#include <iostream>

// Used for setw(), setprecision(), fixed, left
#include <iomanip>

// Used for vector
#include <vector>

// Used for runtime_error and exception handling
#include <stdexcept>

using namespace std;

// Student ticket number
const long long STUDENT_ID = 431520LL;

// Number of iterations required by the task
const long long N = 100000000LL;

// Block size = 10 * student ticket number
const long long BLOCK_SIZE = 10LL * STUDENT_ID;

// Number of repeated runs for averaging time
const int REPEATS = 3;

// This structure stores all data needed by one worker thread
struct WorkerData
{
    // Thread number/id
    int workerId;

    // Start and end index of the block assigned to this thread
    long long startIndex;
    long long endIndex;

    // If true, the thread must stop working and exit
    bool terminate;

    // Event used by the main thread to tell this worker to start working
    HANDLE startEvent;

    // Event used by the worker to tell the main thread that the block is finished
    HANDLE doneEvent;

    // Pointer to the shared total sum
    long double* totalSum;

    // Pointer to the critical section used to protect totalSum
    CRITICAL_SECTION* resultLock;
};

// This structure stores the result of one experiment
struct ExperimentResult
{
    // Number of threads used
    int threads;

    // Average execution time in microseconds
    double avgMicroseconds;

    // Calculated value of pi
    long double pi;
};

// This is the function executed by each worker thread.
// Win32 thread functions must return DWORD and use WINAPI.
DWORD WINAPI WorkerProc(LPVOID parameter)
{
    // Convert generic LPVOID parameter back to WorkerData pointer
    WorkerData* data = static_cast<WorkerData*>(parameter);

    // Step size for numerical integration: step = 1 / N
    const long double step = 1.0L / static_cast<long double>(N);

    // Worker keeps running until terminate becomes true
    while (true)
    {
        // Wait until the main thread gives work to this worker.
        // The thread sleeps here until startEvent is signaled.
        WaitForSingleObject(data->startEvent, INFINITE);

        // If the main thread says there is no more work, exit the loop
        if (data->terminate)
        {
            break;
        }

        // Local sum for this worker's current block.
        // Each thread calculates its own local sum first.
        long double localSum = 0.0L;

        // Calculate the assigned block of iterations
        for (long long i = data->startIndex; i < data->endIndex; ++i)
        {
            // Formula: x_i = (i + 0.5) / N
            long double x = (static_cast<long double>(i) + 0.5L) * step;

            // Add function value 4 / (1 + x^2) to local sum
            localSum += 4.0L / (1.0L + x * x);
        }

        // totalSum is shared between all threads.
        // Therefore, only one thread can update it at a time.
        EnterCriticalSection(data->resultLock);

        // Add this thread's local result to the shared total sum
        *(data->totalSum) += localSum;

        // Leave the protected section
        LeaveCriticalSection(data->resultLock);

        // Signal to the main thread that this worker finished its current block
        SetEvent(data->doneEvent);

        // The worker does not terminate here.
        // The main thread will suspend it, assign another block, and resume it.
    }

    // Thread finishes successfully
    return 0;
}

// Runs one experiment using a given number of threads
ExperimentResult RunOnce(int threadCount)
{
    // Check if the number of threads is valid
    if (threadCount <= 0 || threadCount > MAXIMUM_WAIT_OBJECTS)
    {
        throw runtime_error("Invalid number of threads.");
    }

    // Shared total sum of all thread calculations
    long double totalSum = 0.0L;

    // Index where the next free block starts
    long long nextStart = 0;

    // Critical section for protecting totalSum
    CRITICAL_SECTION resultLock;
    InitializeCriticalSection(&resultLock);

    // Array of worker data structures
    vector<WorkerData> workers(threadCount);

    // Array of thread handles
    vector<HANDLE> threadHandles(threadCount);

    // Array of done events, used to know which worker finished a block
    vector<HANDLE> doneEvents(threadCount);

    // Create all worker threads
    for (int i = 0; i < threadCount; ++i)
    {
        // Initialize worker data
        workers[i].workerId = i;
        workers[i].startIndex = 0;
        workers[i].endIndex = 0;
        workers[i].terminate = false;

        // Give worker access to shared total sum
        workers[i].totalSum = &totalSum;

        // Give worker access to critical section
        workers[i].resultLock = &resultLock;

        // Create event for starting the worker
        workers[i].startEvent = CreateEvent(
            nullptr, // default security
            FALSE,   // auto-reset event
            FALSE,   // initial state: non-signaled
            nullptr  // no event name
        );

        // Create event for reporting that the worker finished a block
        workers[i].doneEvent = CreateEvent(
            nullptr, // default security
            FALSE,   // auto-reset event
            FALSE,   // initial state: non-signaled
            nullptr  // no event name
        );

        // Check if events were created successfully
        if (workers[i].startEvent == nullptr || workers[i].doneEvent == nullptr)
        {
            throw runtime_error("CreateEvent failed.");
        }

        // Store doneEvent in separate array for WaitForMultipleObjects
        doneEvents[i] = workers[i].doneEvent;

        // Create thread in suspended state.
        // This follows the professor's requirement.
        threadHandles[i] = CreateThread(
            nullptr,            // default security
            0,                  // default stack size
            WorkerProc,         // function executed by the thread
            &workers[i],        // parameter passed to the thread
            CREATE_SUSPENDED,   // create thread suspended
            nullptr             // thread ID not needed
        );

        // Check if thread was created successfully
        if (threadHandles[i] == nullptr)
        {
            throw runtime_error("CreateThread failed.");
        }
    }

    // Variables for high-precision time measurement
    LARGE_INTEGER frequency;
    LARGE_INTEGER startTime;
    LARGE_INTEGER finishTime;

    // Get timer frequency
    QueryPerformanceFrequency(&frequency);

    // Start measuring time
    QueryPerformanceCounter(&startTime);

    // Number of currently active workers
    int activeWorkers = 0;

    // Give the first block of work to each thread
    for (int i = 0; i < threadCount; ++i)
    {
        // If there is still work to assign
        if (nextStart < N)
        {
            // Assign block start
            workers[i].startIndex = nextStart;

            // Assign block end.
            // min prevents endIndex from going beyond N.
            workers[i].endIndex = min(nextStart + BLOCK_SIZE, N);

            // Move nextStart to the next free block
            nextStart = workers[i].endIndex;

            // This worker is now active
            activeWorkers++;

            // Resume the suspended thread
            ResumeThread(threadHandles[i]);

            // Signal the thread to start working
            SetEvent(workers[i].startEvent);
        }
        else
        {
            // If no work is available, tell the thread to terminate
            workers[i].terminate = true;

            // Resume the thread so it can see terminate = true and exit
            ResumeThread(threadHandles[i]);

            // Signal the thread
            SetEvent(workers[i].startEvent);
        }
    }

    // Dynamic distribution of blocks.
    // When a worker finishes, it receives the next available block.
    while (activeWorkers > 0)
    {
        // Wait until any worker finishes its current block
        DWORD waitResult = WaitForMultipleObjects(
            threadCount,       // number of events
            doneEvents.data(), // array of done events
            FALSE,             // wait for any one event
            INFINITE           // wait forever
        );

        // Check if waiting failed
        if (waitResult < WAIT_OBJECT_0 || waitResult >= WAIT_OBJECT_0 + threadCount)
        {
            throw runtime_error("WaitForMultipleObjects failed.");
        }

        // Find which worker finished
        int finishedWorker = static_cast<int>(waitResult - WAIT_OBJECT_0);

        // Suspend the worker after it has finished its current block.

        SuspendThread(threadHandles[finishedWorker]);

        // If there is still another block to process
        if (nextStart < N)
        {
            // Assign new block start
            workers[finishedWorker].startIndex = nextStart;

            // Assign new block end
            workers[finishedWorker].endIndex = min(nextStart + BLOCK_SIZE, N);

            // Move nextStart to the next free block
            nextStart = workers[finishedWorker].endIndex;

            // Resume the worker
            ResumeThread(threadHandles[finishedWorker]);

            // Signal the worker to start the new block
            SetEvent(workers[finishedWorker].startEvent);
        }
        else
        {
            // If no blocks remain, tell this worker to terminate
            workers[finishedWorker].terminate = true;

            // Resume the worker so it can exit
            ResumeThread(threadHandles[finishedWorker]);

            // Signal the worker to wake up and check terminate
            SetEvent(workers[finishedWorker].startEvent);

            // One less active worker
            activeWorkers--;
        }
    }

    // Wait until all threads fully finish execution
    WaitForMultipleObjects(
        threadCount,
        threadHandles.data(),
        TRUE,      // wait for all threads
        INFINITE
    );

    // Stop measuring time
    QueryPerformanceCounter(&finishTime);

    // Convert measured time to microseconds
    double microseconds =
        (static_cast<double>(finishTime.QuadPart - startTime.QuadPart) * 1000000.0) /
        static_cast<double>(frequency.QuadPart);

    // Close all Windows handles to avoid resource leaks
    for (int i = 0; i < threadCount; ++i)
    {
        CloseHandle(threadHandles[i]);
        CloseHandle(workers[i].startEvent);
        CloseHandle(workers[i].doneEvent);
    }

    // Delete critical section after using it
    DeleteCriticalSection(&resultLock);

    // Final pi value.
    // Since step = 1 / N, pi = totalSum * step = totalSum / N.
    long double pi = totalSum / static_cast<long double>(N);

    // Return result of this experiment
    return { threadCount, microseconds, pi };
}

// Runs the same experiment several times and calculates average time
ExperimentResult RunAverage(int threadCount)
{
    // Total time of all repeated runs
    double totalTime = 0.0;

    // Last calculated pi value
    long double lastPi = 0.0L;

    // Repeat experiment REPEATS times
    for (int i = 0; i < REPEATS; ++i)
    {
        // Run one experiment
        ExperimentResult result = RunOnce(threadCount);

        // Add execution time
        totalTime += result.avgMicroseconds;

        // Store pi value
        lastPi = result.pi;
    }

    // Return average execution time and pi value
    return {
        threadCount,
        totalTime / REPEATS,
        lastPi
    };
}

// Main function: program starts here
int main()
{
    // Thread counts required by the task
    const int threadCounts[] = { 1, 2, 4, 8, 12, 16 };

    // Print general program information
    cout << "Lab 3.1 Win32 API" << endl;
    cout << "Formula: pi = (sum(4 / (1 + x_i^2))) / N" << endl;
    cout << "x_i = (i + 0.5) / N" << endl;
    cout << "N = " << N << endl;
    cout << "Student ticket number = " << STUDENT_ID << endl;
    cout << "Block size = 10 * student ticket number = " << BLOCK_SIZE << endl;
    cout << "Repeats for average = " << REPEATS << endl;
    cout << "Threads to test: 1, 2, 4, 8, 12, 16" << endl;
    cout << endl;

    // Print table header
    cout << left
         << setw(12) << "Threads"
         << setw(24) << "Avg time, microsec"
         << "Pi value" << endl;

    cout << string(60, '-') << endl;

    try
    {
        // Run experiment for each required thread count
        for (int threads : threadCounts)
        {
            // Run test and calculate average time
            ExperimentResult result = RunAverage(threads);

            // Print result row
            cout << left
                 << setw(12) << result.threads
                 << setw(24) << fixed << setprecision(0) << result.avgMicroseconds
                 << setprecision(15) << static_cast<double>(result.pi)
                 << endl;
        }
    }
    catch (const exception& ex)
    {
        // Print error message if something fails
        cerr << "Error: " << ex.what() << endl;
        return 1;
    }

    // Program finished successfully
    cout << endl;
    cout << "Done." << endl;

    return 0;
}
