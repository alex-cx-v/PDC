// Lab12.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

/*
 ===========================================================================
 КОМАНДИ ДЛЯ ЗАПУСКУ (WINDOWS):
 ===========================================================================

 0. ПІДГОТОВКА (ОБОВ'ЯЗКОВО):
    Знайдіть у меню Пуск: "x64 Native Tools Command Prompt for VS 2022"
    Запустіть її.
    Перейдіть у папку з файлом

 1. КОМПІЛЯЦІЯ:
    cl /EHsc /openmp /O2 Lab12.cpp /Fe:Lab12.exe /I "C:\Program Files (x86)\Microsoft SDKs\MPI\Include" /link /LIBPATH:"C:\Program Files (x86)\Microsoft SDKs\MPI\Lib\x64" msmpi.lib

 2. ЗАПУСК (Тестування на різній кількості процесорів):

    mpiexec -n 1 Lab12.exe
    mpiexec -n 2 Lab12.exe
    mpiexec -n 4 Lab12.exe
    mpiexec -n 8 Lab12.exe

    (Для зміни кількості потоків OpenMP: set OMP_NUM_THREADS=2 перед запуском)
 ===========================================================================
*/

#include <mpi.h>
#include <omp.h>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <climits>

using namespace std;

// Розмір масиву для сортування
const int N = 20000;

// Функція послідовного сортування "бульбашкою" (для порівняння часу)
void sequential_bubble_sort(vector<int>& arr) {
    int n = (int)arr.size();
    bool swapped;
    for (int i = 0; i < n - 1; i++) {
        swapped = false;
        for (int j = 0; j < n - i - 1; j++) {
            if (arr[j] > arr[j + 1]) {
                swap(arr[j], arr[j + 1]);
                swapped = true;
            }
        }
        if (!swapped) break;
    }
}

int main(int argc, char** argv) {
    int provided;
    // Ініціалізація MPI з підтримкою багатопотоковості
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    // --- 1. ПІДГОТОВКА ДАНИХ ТА ВИРІВНЮВАННЯ (PADDING) ---
    // Розмір масиву вирівнюється до найближчого числа, кратного кількості процесорів
    int N_padded = size * ((N + size - 1) / size);
    int local_n = N_padded / size;

    vector<int> global_arr;
    vector<int> local_arr(local_n);
    vector<int> neighbor_arr(local_n);
    vector<int> merged_arr(local_n * 2);

    double t_seq_start, t_seq_end, t_par_start, t_par_end;

    if (rank == 0) {
        global_arr.resize(N_padded);
        srand((unsigned)time(0));

        // Генерація даних
        for (int i = 0; i < N_padded; i++) {
            if (i < N) global_arr[i] = rand() % 10000;
            else global_arr[i] = INT_MAX; // Заповнення максимальними значеннями
        }

        cout << "Sorting array of size " << N << " on " << size << " processes." << endl;
        if (N_padded > N) cout << " (Padded size: " << N_padded << ")" << endl;

        // --- 2. ПОСЛІДОВНЕ СОРТУВАННЯ (Rank 0) ---
        // Створення копії для коректного порівняння
        vector<int> seq_copy = global_arr;
        cout << "Running Sequential Bubble Sort (Rank 0)... ";

        t_seq_start = MPI_Wtime();
        sequential_bubble_sort(seq_copy);
        t_seq_end = MPI_Wtime();

        cout << "Done. Time: " << t_seq_end - t_seq_start << " s" << endl;
    }

    MPI_Barrier(MPI_COMM_WORLD); // Синхронізація процесів перед стартом паралельного алгоритму
    t_par_start = MPI_Wtime();

    // Розсилання даних по процесорах
    // Використовується тернарний оператор для передачі вказівника тільки на root-процесорі
    MPI_Scatter(rank == 0 ? global_arr.data() : NULL, local_n, MPI_INT,
        local_arr.data(), local_n, MPI_INT,
        0, MPI_COMM_WORLD);

    // --- 3. ПАРАЛЕЛЬНЕ СОРТУВАННЯ (ODD-EVEN TRANSPOSITION) ---

    // Етап А: Початкове локальне сортування
    // Для прискорення локальної частини використовується швидке сортування
    sort(local_arr.begin(), local_arr.end());

    // Етап Б: Цикл обмінів (кількість фаз дорівнює кількості процесорів)
    for (int phase = 0; phase < size; phase++) {
        int partner = -1;

        // Визначення для обміну (парна/непарна ітерація)
        if (phase % 2 == 0) { // Парна фаза
            if (rank % 2 == 0) partner = rank + 1; // Парний обмінюється з правим
            else partner = rank - 1;               // Непарний обмінюється з лівим
        }
        else {              // Непарна фаза
            if (rank % 2 != 0) partner = rank + 1; // Непарний обмінюється з правим
            else partner = rank - 1;               // Парний обмінюється з лівим
        }

        // Перевірка на вихід за межі комунікатора
        if (partner < 0 || partner >= size) continue;

        // Обмін масивами
        MPI_Sendrecv(local_arr.data(), local_n, MPI_INT, partner, 0,
            neighbor_arr.data(), local_n, MPI_INT, partner, 0,
            MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        // Порівняння та злиття (Compare-Split)
        // Якщо поточний ранг менший -> залишаються менші числа (Keep Low)
        // Якщо поточний ранг більший -> залишаються більші числа (Keep High)
        if (rank < partner) {
            // Злиття: вибір local_n найменших елементів
            int i = 0, j = 0, k = 0;
            while (k < local_n) {
                if (local_arr[i] < neighbor_arr[j]) merged_arr[k++] = local_arr[i++];
                else merged_arr[k++] = neighbor_arr[j++];
            }
            // Оновлення локального масиву
            for (int m = 0; m < local_n; m++) local_arr[m] = merged_arr[m];
        }
        else {
            // Злиття: вибір local_n найбільших елементів (рух з кінця масивів)
            int i = local_n - 1, j = local_n - 1, k = local_n - 1;
            while (k >= 0) {
                if (local_arr[i] > neighbor_arr[j]) merged_arr[k--] = local_arr[i--];
                else merged_arr[k--] = neighbor_arr[j--];
            }
            // Оновлення локального масиву
            for (int m = 0; m < local_n; m++) local_arr[m] = merged_arr[m];
        }
    }

    // Збір відсортованих частин на нульовому процесорі
    MPI_Gather(local_arr.data(), local_n, MPI_INT,
        global_arr.data(), local_n, MPI_INT,
        0, MPI_COMM_WORLD);

    t_par_end = MPI_Wtime();

    // --- 4. ВИВЕДЕННЯ РЕЗУЛЬТАТІВ ---
    if (rank == 0) {
        double t_seq = t_seq_end - t_seq_start;
        double t_par = t_par_end - t_par_start;

        cout << "------------------------------------------------" << endl;
        cout << "RESULTS (N=" << N << ", P=" << size << "):" << endl;
        cout << "  Sequential Time: " << t_seq << " s" << endl;
        cout << "  Parallel Time:   " << t_par << " s" << endl;
        if (t_par > 0)
            cout << "  Speedup:         " << t_seq / t_par << " times" << endl;

        // Перевірка коректності сортування
        bool sorted = true;
        for (int i = 0; i < N - 1; i++) {
            if (global_arr[i] > global_arr[i + 1]) {
                sorted = false;
                break;
            }
        }
        cout << "  Verification:    " << (sorted ? "PASSED (Sorted)" : "FAILED") << endl;
        cout << "------------------------------------------------" << endl;
    }

    MPI_Finalize();
    return 0;
}

// Run program: Ctrl + F5 or Debug > Start Without Debugging menu
// Debug program: F5 or Debug > Start Debugging menu

// Tips for Getting Started: 
//   1. Use the Solution Explorer window to add/manage files
//   2. Use the Team Explorer window to connect to source control
//   3. Use the Output window to see build output and other messages
//   4. Use the Error List window to view errors
//   5. Go to Project > Add New Item to create new code files, or Project > Add Existing Item to add existing code files to the project
//   6. In the future, to open this project again, go to File > Open > Project and select the .sln file
