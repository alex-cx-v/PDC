// Lab13.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <omp.h>
#include <iostream>
#include <vector>
#include <cmath>
#include <iomanip>

using namespace std;

// -------------------------------------------------------------------
// НАЛАШТУВАННЯ ПАРАМЕТРІВ
// -------------------------------------------------------------------
const double A = 0.0;           // Нижня межа інтегрування
const double B = 10.0;          // Верхня межа (значення x)
const long N_STEPS = 100000000; // Кількість кроків розбиття (100 млн для навантаження)

// Підінтегральна функція згідно із завданням: (8x^2 + 16x + 17) * cos(4x)
double f(double x) {
    return (8 * x * x + 16 * x + 17) * cos(4 * x);
}

// Функція обчислення інтеграла методом трапецій
// a, b - межі інтегрування, n - кількість кроків, threads - кількість потоків
double trapezoidal_integral(double a, double b, long n, int threads) {
    double h = (b - a) / n;
    // Початкове значення суми: (f(a) + f(b)) / 2
    double sum = (f(a) + f(b)) / 2.0;

    // Встановлення заданої кількості потоків для цієї ділянки коду
    omp_set_num_threads(threads);

    // Директива OpenMP для розпаралелення циклу
    // reduction(+:sum) забезпечує безпечне додавання часткових сум кожного потоку 
    // до спільної змінної sum без стану гонки (race condition).
#pragma omp parallel for reduction(+:sum)
    for (long i = 1; i < n; i++) {
        double x = a + i * h;
        sum += f(x);
    }

    // Повернення результату інтегрування: сума * крок
    return sum * h;
}

int main() {
    cout << "Lab 13: Definite Integral Calculation (Trapezoidal Rule) with OpenMP" << endl;
    cout << "Function: (8x^2 + 16x + 17) * cos(4x)" << endl;
    cout << "Interval: [" << A << ", " << B << "]" << endl;
    cout << "Steps:    " << N_STEPS << endl << endl;

    // Заголовок таблиці результатів
    cout << "------------------------------------------------------------------" << endl;
    cout << setw(10) << "Threads" << " | "
        << setw(15) << "Time (sec)" << " | "
        << setw(15) << "Result" << " | "
        << setw(10) << "Speedup" << endl;
    cout << "------------------------------------------------------------------" << endl;

    double base_time = 0.0; // Час послідовного виконання (на 1 потоці) для розрахунку прискорення

    // Список кількості потоків для тестування
    vector<int> thread_counts = { 1, 2, 4, 8, 12 };

    for (int threads : thread_counts) {
        // Замір часу початку виконання
        double start = omp_get_wtime();

        // Виклик функції обчислення
        double result = trapezoidal_integral(A, B, N_STEPS, threads);

        // Замір часу завершення
        double end = omp_get_wtime();
        double duration = end - start;

        // Фіксація часу однопотокового виконання як базового
        if (threads == 1) {
            base_time = duration;
        }

        // Розрахунок прискорення (Speedup = T_serial / T_parallel)
        double speedup = base_time / duration;

        // Виведення рядка таблиці
        cout << setw(10) << threads << " | "
            << setw(15) << fixed << setprecision(5) << duration << " | "
            << setw(15) << fixed << setprecision(5) << result << " | "
            << setw(10) << fixed << setprecision(2) << speedup << "x" << endl;
    }
    cout << "------------------------------------------------------------------" << endl;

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
