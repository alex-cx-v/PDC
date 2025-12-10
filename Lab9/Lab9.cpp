// Lab9.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <vector>
#include <omp.h>
#include <ctime>
#include <cstdlib>
#include <windows.h>

using namespace std;

int main() {
    // Налаштування кодування консолі (CP1251)
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    // 1. Введення даних та налаштування
    int n;
    cout << "Введіть розмірність матриці та кількість потоків (n): ";
    cin >> n;

    // Встановлення кількості потоків
    omp_set_num_threads(n);

    // Ініціалізація генератора випадкових чисел
    srand(time(NULL));

    // Створення матриць A та B, а також масивів для результатів C та D
    vector<vector<int>> A(n, vector<int>(n));
    vector<vector<int>> B(n, vector<int>(n));
    vector<int> C(n); // Результати для матриці A
    vector<int> D(n); // Результати для матриці B

    // Заповнення матриць випадковими числами
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            A[i][j] = rand() % 21 - 10; // Числа від -10 до 10
            B[i][j] = rand() % 21 - 10;
        }
    }

    // --- Виведення згенерованих матриць ---
    cout << "\n--- Матриця A ---" << endl;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            cout << A[i][j] << "\t";
        }
        cout << endl;
    }

    cout << "\n--- Матриця B ---" << endl;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            cout << B[i][j] << "\t";
        }
        cout << endl;
    }

    // --- Початок паралельної області ---
#pragma omp parallel
    {
        int tid = omp_get_thread_num();

        // 2. Виведення інформації про роботу (лише master-потік)
#pragma omp master
        {
            cout << "\n===========================================" << endl;
            cout << "Номер лабораторної роботи: 9" << endl;
            cout << "Назва: Алгоритми планування паралельного виконання циклів технології OpenMP" << endl;
            cout << "Група: 302-ТК" << endl;
            cout << "ПІБ: Волков О. В." << endl;
            cout << "Варіант: 8" << endl;
            cout << "Завдання: 8" << endl;
            cout << "===========================================" << endl;
        }
        // Бар'єр для синхронізації
#pragma omp barrier

// 3. Обробка Матриці А (Тип static, chunk = 2)
// Обчислення суми від'ємних елементів
#pragma omp for schedule(static, 2)
        for (int i = 0; i < n; i++) {
            int sum_neg = 0;
            for (int j = 0; j < n; j++) {
                if (A[i][j] < 0) sum_neg += A[i][j];
            }
            C[i] = sum_neg;

            // Вивід інформації про розподіл ітерацій (у критичній секції)
#pragma omp critical
            {
                cout << "[Матриця A | Static ] Рядок " << i
                    << " обробив Потік " << tid
                    << ". Сума: " << sum_neg << endl;
            }
        }

        // 3. Обробка Матриці B (Тип dynamic, chunk = 1)
        // Обчислення суми від'ємних елементів
#pragma omp for schedule(dynamic, 1)
        for (int i = 0; i < n; i++) {
            int sum_neg = 0;
            for (int j = 0; j < n; j++) {
                if (B[i][j] < 0) sum_neg += B[i][j];
            }
            D[i] = sum_neg;

            // Вивід інформації про розподіл ітерацій
#pragma omp critical
            {
                cout << "[Матриця B | Dynamic] Рядок " << i
                    << " обробив Потік " << tid
                    << ". Сума: " << sum_neg << endl;
            }
        }

    }
    // --- Кінець паралельної області ---

    // 4. Виведення підсумкових масивів
    cout << "\n--- Результати (Масиви сум) ---" << endl;
    cout << "Масив C (Static):  ";
    for (int x : C) cout << x << " ";
    cout << endl;

    cout << "Масив D (Dynamic): ";
    for (int x : D) cout << x << " ";
    cout << endl;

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
