// Lab8.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <fstream>
#include <vector>
#include <omp.h>
#include <ctime>
#include <cstdlib>
#include <windows.h>

using namespace std;

// Глобальна змінна для механізму замків
omp_lock_t file_lock;

int main() {
	// Налаштування кодування консолі (CP1251) для коректного відображення кирилиці
	SetConsoleCP(1251);
	SetConsoleOutputCP(1251);

	// 1. Ініціалізація змінних
	int m = 4; // Кількість рядків і потоків
	int n = 5; // Кількість стовпців

	// Встановлення кількості потоків рівною кількості рядків
	omp_set_num_threads(m);

	// Ініціалізація генератора випадкових чисел та замка
	srand(time(NULL));
	omp_init_lock(&file_lock);

	// Створення та заповнення матриці випадковими числами
	vector<vector<int>> A(m, vector<int>(n));
	cout << "Згенерована матриця:" << endl;
	for (int i = 0; i < m; i++) {
		for (int j = 0; j < n; j++) {
			A[i][j] = rand() % 21 - 10; // Діапазон від -10 до 10
			cout << A[i][j] << "\t";
		}
		cout << endl;
	}

	// Відкриття файлу для запису результатів
	ofstream fout("lab8_result.txt");
	if (!fout.is_open()) {
		cout << "Помилка відкриття файлу!" << endl;
		return 1;
	}

	// --- Початок паралельної області ---
#pragma omp parallel
	{
		int tid = omp_get_thread_num(); // ID потоку відповідає номеру рядка

		// 2. Виведення інформації про роботу (виконується лише master-потоком)
#pragma omp master
		{
			fout << "Номер лабораторної роботи: 8" << endl;
			fout << "Назва: Використання функцій блокування та синхронізації технології OpenMP" << endl;
			fout << "Група: 302-ТК" << endl;
			fout << "ПІБ: Волков О. В." << endl;
			fout << "Варіант: 8" << endl;
			fout << "Завдання: 8" << endl;
			fout << "---------------------------" << endl;
		}
		// Бар'єр для синхронізації (очікування завершення запису заголовка)
#pragma omp barrier

// Розрахунок суми від'ємних елементів у відповідному рядку
		int sum_neg = 0;
		for (int j = 0; j < n; j++) {
			if (A[tid][j] < 0) {
				sum_neg += A[tid][j];
			}
		}

		// 3. та 4. Запис у файл із використанням блокування
		bool task_done = false;

		while (!task_done) {
			// Спроба встановити блокування (omp_test_lock повертає true при успіху)
			if (omp_test_lock(&file_lock)) {
				// --- Початок закритої секції ---
#pragma omp critical(file_write)
				{
					fout << "Потік " << tid << ": Початок закритої секції..." << endl;
					fout << "Потік " << tid << " (Рядок " << tid << "): Сума від'ємних = " << sum_neg << endl;
					fout << "Потік " << tid << ": Кінець закритої секції..." << endl;
				}
			// --- Кінець закритої секції ---

			omp_unset_lock(&file_lock); // Зняття блокування
			task_done = true; // Вихід із циклу після успішного запису
			}
			else {
				// Дії у разі зайнятого замка (невдала спроба входу)
				// Використання critical для коректного запису повідомлення про невдачу
#pragma omp critical (file_write)
				{
					fout << "Потік " << tid << ": Невдала спроба увійти до закритої секції (зайнято)..." << endl;
				}
			}
		}
	}
	// --- Кінець паралельної області ---

	// Закриття файлу та знищення замка
	fout.close();
	omp_destroy_lock(&file_lock);

	cout << "Роботу завершено. Результати записані у файл lab8_result.txt" << endl;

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
