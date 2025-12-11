// Lab11.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

/*
 ===========================================================================
 КОМАНДИ ДЛЯ ЗАПУСКУ (WINDOWS):
 ===========================================================================

 0. ПІДГОТОВКА:
    Відкрийте "x64 Native Tools Command Prompt for VS 2022".
    Перейдіть у папку з файлом:
    cd "ШЛЯХ_ДО_ВАШОЇ_ПАПКИ"

 1. КОМПІЛЯЦІЯ:
    cl /EHsc /openmp /O2 Lab11.cpp /Fe:Lab11.exe /I "C:\Program Files (x86)\Microsoft SDKs\MPI\Include" /link /LIBPATH:"C:\Program Files (x86)\Microsoft SDKs\MPI\Lib\x64" msmpi.lib

 2. ЗАПУСК ДЛЯ ЛАБОРАТОРНОЇ (Графіки часу):
    (Використовується N = 1200)
    mpiexec -n 2 Lab11.exe
    mpiexec -n 4 Lab11.exe
    mpiexec -n 6 Lab11.exe
    mpiexec -n 12 Lab11.exe

 3. ЗАПУСК ДЛЯ ПЕРЕВІРКИ РІВНЯННЯ З КАРТИНКИ:
    (Змініть у коді const int N = 3, скомпілюйте і запустіть)
    mpiexec -n 1 Lab11.exe
 ===========================================================================
*/

#include <mpi.h>
#include <omp.h>
#include <iostream>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <iomanip>

using namespace std;

// -------------------------------------------------------------------
// НАЛАШТУВАННЯ
// Для лабораторних вимірів ставте N = 1200.
// Для перевірки прикладу ставте N = 3.
// -------------------------------------------------------------------
const int N = 3;

int main(int argc, char** argv) {
    int provided;
    // Ініціалізація MPI + OpenMP
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    // Перевірка, чи можна розділити матрицю на процесори
    if (N % size != 0) {
        if (rank == 0) cout << "Error: N (" << N << ") must be divisible by " << size << endl;
        MPI_Finalize();
        return 1;
    }

    int rows_per_proc = N / size;
    int cols = N + 1; // N змінних + 1 стовпчик вільних членів (розширена матриця)

    // Основна матриця (зберігається повністю тільки на rank 0 для збору результату)
    vector<double> global_matrix;

    // Локальна частина матриці (смуга рядків)
    vector<double> local_matrix(rows_per_proc * cols);

    // Буфер для отримання рядка-півота (провідного рядка)
    vector<double> pivot_row(cols);

    // Змінні часу
    double t_calc = 0.0;
    double t_comm = 0.0;

    if (rank == 0) {
        global_matrix.resize(N * cols);

        if (N == 3) {
            // Введення системи з картинки:
            // 2x1 + 3x2 + 1x3 = -5
            // 3x1 - 4x2 - 5x3 = 5
            // 2x1 + 2x2 + 3x3 = 2
            double input[3][4] = {
                { 2,  3,  1, -5 },
                { 3, -4, -5,  5 },
                { 2,  2,  3,  2 }
            };
            cout << "Solving specific system from image (N=3)..." << endl;
            for (int i = 0; i < 3; i++)
                for (int j = 0; j < 4; j++)
                    global_matrix[i * cols + j] = input[i][j];
        }
        else {
            // Генерація випадкової великої матриці для тестів швидкодії
            cout << "Generating random matrix (N=" << N << ")..." << endl;
            srand((unsigned)time(0));
            for (int i = 0; i < N * cols; i++) {
                global_matrix[i] = (rand() % 100) - 50; // Числа від -50 до 50
                if (i % cols == i / cols) global_matrix[i] += 100; // Домінантна діагональ
            }
        }
        cout << "Running on " << size << " MPI processes." << endl;
    }

    // Розподіл даних (Scatter)
    MPI_Scatter(global_matrix.data(), rows_per_proc * cols, MPI_DOUBLE,
        local_matrix.data(), rows_per_proc * cols, MPI_DOUBLE,
        0, MPI_COMM_WORLD);

    // =========================================================
    // ПРЯМИЙ ХІД МЕТОДУ ГАУСА (FORWARD ELIMINATION)
    // =========================================================

    for (int k = 0; k < N; k++) { // k - індекс діагонального елемента

        // Визначаємо, хто власник рядка k
        int root_rank = k / rows_per_proc;

        // --- ЕТАП КОМУНІКАЦІЇ (t_mpi) ---
        double t1 = MPI_Wtime();

        if (rank == root_rank) {
            // Власник копіює свій рядок у буфер
            int local_k = k % rows_per_proc;
            for (int j = 0; j < cols; j++) {
                pivot_row[j] = local_matrix[local_k * cols + j];
            }
        }

        // Розсилка провідного рядка всім
        MPI_Bcast(pivot_row.data(), cols, MPI_DOUBLE, root_rank, MPI_COMM_WORLD);

        double t2 = MPI_Wtime();
        t_comm += (t2 - t1);

        // --- ЕТАП ОБЧИСЛЕНЬ (t_c) ---
        double t3 = MPI_Wtime();

        int my_global_start = rank * rows_per_proc;

        // OpenMP розпаралелює цикл по локальних рядках
#pragma omp parallel for
        for (int i = 0; i < rows_per_proc; i++) {
            int global_row_idx = my_global_start + i;

            // Віднімаємо провідний рядок тільки від тих, що знаходяться НИЖЧЕ k
            if (global_row_idx > k) {
                double factor = local_matrix[i * cols + k] / pivot_row[k];

                for (int j = k; j < cols; j++) {
                    local_matrix[i * cols + j] -= factor * pivot_row[j];
                }
            }
        }

        double t4 = MPI_Wtime();
        t_calc += (t4 - t3);
    }

    // Збір результатів назад на 0-й процесор
    MPI_Gather(local_matrix.data(), rows_per_proc * cols, MPI_DOUBLE,
        global_matrix.data(), rows_per_proc * cols, MPI_DOUBLE,
        0, MPI_COMM_WORLD);

    // =========================================================
    // ЗВОРОТНИЙ ХІД (BACK SUBSTITUTION) - Тільки на Rank 0
    // =========================================================
    if (rank == 0) {
        // Зворотний хід виконується послідовно, оскільки матриця вже трикутна
        // Це швидка частина порівняно з прямим ходом
        vector<double> x(N);
        for (int i = N - 1; i >= 0; i--) {
            double sum = 0;
            for (int j = i + 1; j < N; j++) {
                sum += global_matrix[i * cols + j] * x[j];
            }
            x[i] = (global_matrix[i * cols + N] - sum) / global_matrix[i * cols + i];
        }

        // Виведення результатів
        cout << "------------------------------------------------" << endl;
        cout << "RESULTS:" << endl;
        if (N <= 10) {
            cout << "Solution (X): ";
            for (int i = 0; i < N; i++) cout << fixed << setprecision(2) << x[i] << " ";
            cout << endl;
        }
        else {
            cout << "Solution calculated (matrix too large to print)." << endl;
        }

        cout << "------------------------------------------------" << endl;
        cout << "TIMING (Process " << rank << "):" << endl;
        cout << "  Computation Time (t_c):   " << t_calc << " s" << endl;
        cout << "  Communication Time (t_mpi): " << t_comm << " s" << endl;
        cout << "  Total Forward Loop Time:  " << t_calc + t_comm << " s" << endl;

        if (t_comm > 0)
            cout << "  Ratio (t_c / t_mpi):      " << t_calc / t_comm << endl;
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
