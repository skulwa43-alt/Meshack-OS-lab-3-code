// Used for input and output: cout, endl
#include <iostream>

// Used for output formatting: setw(), setprecision(), fixed, left
#include <iomanip>

// Used for vector container
#include <vector>

// OpenMP library.
// It gives functions like omp_get_wtime(), omp_get_max_threads()
// and allows using #pragma omp parallel for.
#include <omp.h>

using namespace std;

// Total number of iterations required by the professor's task
const long long N = 100000000LL;

// Your student ticket number
const int STUDENT_NUMBER = 431520;

// Block size = 10 * student ticket number
// 10 * 431520 = 4315200
const long long BLOCK_SIZE = 10LL * STUDENT_NUMBER;

// Number of times each experiment is repeated
// Repeating helps get a more stable average time
const int REPEATS = 3;

// This structure stores the result of one experiment
struct ExperimentResult
{
    // Number of threads used in the experiment
    int threads;

    // Average execution time in microseconds
    double avgMicroseconds;

    // Calculated value of pi
    long double pi;
};

// This function calculates pi using OpenMP
// numThreads = number of threads to use
// timeMicroseconds = variable where execution time will be saved
long double CalculatePi(int numThreads, double& timeMicroseconds)
{
    // Shared sum for the final result.
    // OpenMP reduction will safely combine partial sums into this variable.
    long double sum = 0.0L;

    // Step size for numerical integration: step = 1 / N
    const long double step = 1.0L / static_cast<long double>(N);

    // Start measuring time using OpenMP timer
    double startTime = omp_get_wtime();

    // OpenMP directive:
    // parallel for        -> divides the loop between several threads
    // num_threads(...)    -> sets the number of threads
    // schedule(dynamic, BLOCK_SIZE) -> gives blocks dynamically to free threads
    // reduction(+:sum)    -> each thread has its own local sum, then all are added safely
#pragma omp parallel for num_threads(numThreads) schedule(dynamic, BLOCK_SIZE) reduction(+:sum)
    for (long long i = 0; i < N; ++i)
    {
        // Formula: x_i = (i + 0.5) / N
        // This is the midpoint of each small interval
        long double x = (static_cast<long double>(i) + 0.5L) * step;

        // Add value of function 4 / (1 + x^2) to the sum
        // This comes from the integral formula for pi:
        // pi = integral from 0 to 1 of 4 / (1 + x^2) dx
        sum += 4.0L / (1.0L + x * x);
    }

    // Stop measuring time
    double finishTime = omp_get_wtime();

    // Convert execution time from seconds to microseconds
    timeMicroseconds = (finishTime - startTime) * 1000000.0;

    // Final formula:
    // pi ≈ sum * step
    return sum * step;
}

// This function runs the same experiment several times
// and returns the average execution time
ExperimentResult RunAverage(int threadCount)
{
    // Total time for all repeated runs
    double totalTime = 0.0;

    // Stores the last calculated value of pi
    long double lastPi = 0.0L;

    // Repeat the experiment REPEATS times
    for (int i = 0; i < REPEATS; ++i)
    {
        // Time of one run
        double elapsedMicroseconds = 0.0;

        // Calculate pi using threadCount threads
        lastPi = CalculatePi(threadCount, elapsedMicroseconds);

        // Add this run time to total time
        totalTime += elapsedMicroseconds;
    }

    // Return number of threads, average time, and pi value
    return {
        threadCount,
        totalTime / REPEATS,
        lastPi
    };
}

// Program starts here
int main()
{
    // Disables dynamic change of number of threads by OpenMP.
    // This means OpenMP should use exactly the number of threads we request.
    omp_set_dynamic(0);

    // Thread counts required by the task
    const int threadCounts[] = { 1, 2, 4, 8, 12, 16 };

    // Print general information about the experiment
    cout << "Lab 3.2 OpenMP" << endl;
    cout << "Formula: pi = (sum(4 / (1 + x_i^2))) / N" << endl;
    cout << "x_i = (i + 0.5) / N" << endl;
    cout << "N = " << N << endl;
    cout << "Student ticket number = " << STUDENT_NUMBER << endl;
    cout << "Block size = 10 * student ticket number = " << BLOCK_SIZE << endl;
    cout << "Schedule type: dynamic" << endl;
    cout << "Repeats for average = " << REPEATS << endl;

    // Shows the maximum number of threads available on this system
    cout << "OpenMP max threads available: " << omp_get_max_threads() << endl;

    // Shows which thread numbers will be tested
    cout << "Threads to test: 1, 2, 4, 8, 12, 16" << endl;
    cout << endl;

    // Print table header
    cout << left
         << setw(12) << "Threads"
         << setw(24) << "Avg time, microsec"
         << "Pi value" << endl;

    // Print separator line
    cout << string(60, '-') << endl;

    // Run the experiment for each required number of threads
    for (int threads : threadCounts)
    {
        // Run calculation several times and get average result
        ExperimentResult result = RunAverage(threads);

        // Print one row of the result table
        cout << left
             << setw(12) << result.threads
             << setw(24) << fixed << setprecision(0) << result.avgMicroseconds
             << setprecision(15) << static_cast<double>(result.pi)
             << endl;
    }

    // Program finished successfully
    cout << endl;
    cout << "Done." << endl;

    return 0;
}
