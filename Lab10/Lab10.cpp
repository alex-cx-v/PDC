// Lab10.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

// Lab10.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

/*
 ===========================================================================
 КОМАНДИ ДЛЯ ЗАПУСКУ (WINDOWS):
 ===========================================================================

 0. ПІДГОТОВКА (ОБОВ'ЯЗКОВО):
    Знайдіть у меню Пуск програму: "x64 Native Tools Command Prompt for VS 2022"
    Запустіть її.
    Перейдіть у папку з файлом (скопіюйте свій шлях):

 1. КОМПІЛЯЦІЯ:
    cl /EHsc /openmp /O2 Lab10.cpp /Fe:Lab10.exe /I "C:\Program Files (x86)\Microsoft SDKs\MPI\Include" /link /LIBPATH:"C:\Program Files (x86)\Microsoft SDKs\MPI\Lib\x64" msmpi.lib

 2. ЕТАП 1 (Смуги + Bcast):
    mpiexec -n 2 Lab10.exe 1
    mpiexec -n 4 Lab10.exe 1
    mpiexec -n 8 Lab10.exe 1

 3. ЕТАП 2 (Кільцева топологія):
    mpiexec -n 2 Lab10.exe 2
    mpiexec -n 4 Lab10.exe 2
    mpiexec -n 8 Lab10.exe 2

 4. ЕТАП 3 (OpenMP):
    (У цій консолі використовуйте set)

    set OMP_NUM_THREADS=2
    mpiexec -n 1 Lab10.exe 3

    set OMP_NUM_THREADS=4
    mpiexec -n 1 Lab10.exe 3

    set OMP_NUM_THREADS=8
    mpiexec -n 1 Lab10.exe 3
 ===========================================================================
*/

#include <mpi.h>
#include <omp.h>
#include <iostream>
#include <vector>
#include <cstdlib>
#include <ctime>

using namespace std;

const int N = 1600; // Розмір матриці (має ділитися на к-ть процесорів)

// Функція для заповнення матриці випадковими числами
void fill(vector<double>& M) {
    for (int i = 0; i < M.size(); i++) M[i] = rand() % 10;
}

// -----------------------------------------------------------------------
// ЕТАП 1: MPI (Схема: Розподіл A смугами, повна копія B у всіх)
// -----------------------------------------------------------------------
void stage1_mpi(int rank, int size) {
    int rows = N / size; // Кількість рядків на один процес

    // Виділення пам'яті під локальні буфери
    vector<double> local_A(rows * N);
    vector<double> B(N * N); // Матриця B зберігається повністю
    vector<double> local_C(rows * N);
    vector<double> A, C;

    // Підготовка даних на нульовому процесорі
    if (rank == 0) {
        A.resize(N * N);
        C.resize(N * N);
        fill(A);
        fill(B);
        cout << "Stage 1 (Striped) start on " << size << " procs..." << endl;
    }

    double t_start = MPI_Wtime();

    // Розсилання смуг матриці А процесам
    MPI_Scatter(A.data(), rows * N, MPI_DOUBLE, local_A.data(), rows * N, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    // Розсилання повної матриці B всім процесам
    MPI_Bcast(B.data(), N * N, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    double t_comm = MPI_Wtime(); // Фіксація часу завершення комунікацій

    // Виконання множення локальної смуги A на матрицю B
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < N; j++) {
            double sum = 0;
            for (int k = 0; k < N; k++) {
                sum += local_A[i * N + k] * B[k * N + j];
            }
            local_C[i * N + j] = sum;
        }
    }

    // Збір обчислених смуг на нульовому процесорі
    MPI_Gather(local_C.data(), rows * N, MPI_DOUBLE, C.data(), rows * N, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    double t_end = MPI_Wtime();

    // Виведення результатів
    if (rank == 0) {
        cout << "Total Time: " << t_end - t_start << " s" << endl;
        cout << "Comm overhead: " << (t_comm - t_start) << " s" << endl;
    }
}

// -----------------------------------------------------------------------
// ЕТАП 2: MPI (Схема: Кільцева топологія)
// -----------------------------------------------------------------------
void stage2_ring(int rank, int size) {
    int block = N / size; // Розмір блоку даних

    vector<double> local_A(block * N);
    vector<double> local_B(block * N); // Буфер для частини B (транспонованої)
    vector<double> local_C(block * N, 0);

    vector<double> A, B_full, C;

    // Ініціалізація даних
    if (rank == 0) {
        A.resize(N * N);
        B_full.resize(N * N);
        C.resize(N * N);
        fill(A);
        fill(B_full);
        cout << "Stage 2 (Ring) start on " << size << " procs..." << endl;

        // Транспонування матриці B для коректної розсилки вертикальних смуг як блоків пам'яті
        vector<double> B_temp = B_full;
        for (int i = 0; i < N; i++)
            for (int j = 0; j < N; j++)
                B_full[j * N + i] = B_temp[i * N + j];
    }

    MPI_Barrier(MPI_COMM_WORLD);
    double t_start = MPI_Wtime();

    // Розподіл даних по процесах
    MPI_Scatter(A.data(), block * N, MPI_DOUBLE, local_A.data(), block * N, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    MPI_Scatter(B_full.data(), block * N, MPI_DOUBLE, local_B.data(), block * N, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    int next = (rank + 1) % size;
    int prev = (rank - 1 + size) % size;
    int current_b_part = rank; // Індекс поточної частини матриці B

    // Основний цикл кільцевого алгоритму
    for (int step = 0; step < size; step++) {
        int col_shift = current_b_part * block; // Глобальний зсув стовпців

        // Множення локальної смуги A на поточний блок B
        for (int i = 0; i < block; i++) {
            for (int j = 0; j < block; j++) {
                double sum = 0;
                for (int k = 0; k < N; k++) {
                    // local_B тут транспонована, тому доступ послідовний
                    sum += local_A[i * N + k] * local_B[j * N + k];
                }
                // Запис результату у відповідну позицію
                local_C[i * N + (col_shift + j)] = sum;
            }
        }

        // Обмін блоками матриці B по колу
        MPI_Sendrecv_replace(local_B.data(), block * N, MPI_DOUBLE, next, 0, prev, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        // Оновлення індексу частини B (отримано попередній блок)
        current_b_part = (current_b_part - 1 + size) % size;
    }

    // Збір результатів
    MPI_Gather(local_C.data(), block * N, MPI_DOUBLE, C.data(), block * N, MPI_DOUBLE, 0, MPI_COMM_WORLD);

    double t_end = MPI_Wtime();
    if (rank == 0) cout << "Ring Time: " << t_end - t_start << " s" << endl;
}

// -----------------------------------------------------------------------
// ЕТАП 3: OpenMP (Виконується на одному вузлі)
// -----------------------------------------------------------------------
void stage3_omp() {
    vector<double> A(N * N), B(N * N), C(N * N);
    fill(A); fill(B);

    int threads = omp_get_max_threads();
    cout << "Stage 3 (OpenMP) start with " << threads << " threads..." << endl;

    double t_start = omp_get_wtime();

    // Розпаралелювання зовнішнього циклу за допомогою OpenMP
#pragma omp parallel for schedule(static)
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            double sum = 0;
            for (int k = 0; k < N; k++) {
                sum += A[i * N + k] * B[k * N + j];
            }
            C[i * N + j] = sum;
        }
    }

    double t_end = omp_get_wtime();
    cout << "OpenMP Time: " << t_end - t_start << " s" << endl;
}

int main(int argc, char** argv) {
    int provided;
    // Ініціалізація MPI з підтримкою потоків
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    // Перевірка аргументів запуску
    if (argc < 2) {
        if (rank == 0) cout << "Run with arg: 1 (MPI Striped), 2 (MPI Ring), 3 (OpenMP)" << endl;
        MPI_Finalize();
        return 0;
    }

    int mode = atoi(argv[1]);

    if (mode == 1) {
        stage1_mpi(rank, size);
    }
    else if (mode == 2) {
        stage2_ring(rank, size);
    }
    else if (mode == 3) {
        // Запуск OpenMP тільки на головному процесі
        if (rank == 0) stage3_omp();
        MPI_Barrier(MPI_COMM_WORLD);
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
