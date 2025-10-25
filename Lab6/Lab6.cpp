#include <iostream>
#include <vector>
#include <iomanip>
#include <omp.h>
#include <windows.h>

using namespace std;

// ===================
// Функція для створення мінору
// ===================
vector<vector<double>> getMinor(const vector<vector<double>>& matrix, int row, int col) {
    int n = matrix.size();
    vector<vector<double>> minor(n - 1, vector<double>(n - 1));
    int r = 0, c = 0;
    for (int i = 0; i < n; i++) {
        if (i == row) continue;
        c = 0;
        for (int j = 0; j < n; j++) {
            if (j == col) continue;
            minor[r][c] = matrix[i][j];
            c++;
        }
        r++;
    }
    return minor;
}

// ===================
// Метод Лапласа (розклад по першому рядку)
// Використовується паралельний for OpenMP
// ===================
double determinantLaplace(const vector<vector<double>>& matrix) {
    int n = matrix.size();
    if (n == 1) return matrix[0][0];
    if (n == 2) return matrix[0][0] * matrix[1][1] - matrix[0][1] * matrix[1][0];

    double det = 0.0;
#pragma omp parallel for reduction(+:det)
    for (int j = 0; j < n; j++) {
        vector<vector<double>> minor = getMinor(matrix, 0, j);
        double cofactor = ((j % 2 == 0) ? 1 : -1) * matrix[0][j] * determinantLaplace(minor);
        det += cofactor;
    }
    return det;
}

// ===================
// Обчислення детермінанта 3x3 за правилом Саррюса
// ===================
double determinant3x3(const vector<vector<double>>& m) {
    return m[0][0] * m[1][1] * m[2][2] +
        m[0][1] * m[1][2] * m[2][0] +
        m[0][2] * m[1][0] * m[2][1]
        - m[0][2] * m[1][1] * m[2][0]
        - m[0][0] * m[1][2] * m[2][1]
        - m[0][1] * m[1][0] * m[2][2];
}

// ===================
// Метод зведення до верхньої трикутної форми (метод Гауса)
// ===================
double determinantTriangular(vector<vector<double>> matrix) {
    int n = matrix.size();
    double det = 1.0;
    for (int i = 0; i < n; i++) {
        if (matrix[i][i] == 0) {
            int swapRow = i + 1;
            while (swapRow < n && matrix[swapRow][i] == 0) swapRow++;
            if (swapRow == n) return 0;
            swap(matrix[i], matrix[swapRow]);
            det *= -1;
        }
        for (int j = i + 1; j < n; j++) {
            double factor = matrix[j][i] / matrix[i][i];
            for (int k = i; k < n; k++)
                matrix[j][k] -= factor * matrix[i][k];
        }
    }
    for (int i = 0; i < n; i++)
        det *= matrix[i][i];
    return det;
}

// ===================
// Головна функція
// ===================
int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    cout << fixed << setprecision(5);

    int n;
    cout << "Введіть розмірність квадратної матриці n: ";
    cin >> n;

    vector<vector<double>> matrix(n, vector<double>(n));
    cout << "Введіть елементи матриці (" << n << "x" << n << "):\n";
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            cin >> matrix[i][j];

    cout << "\nВиберіть метод обчислення детермінанта:\n";
    cout << "1 — Матриця 1x1\n";
    cout << "2 — Матриця 2x2\n";
    cout << "3 — Матриця 3x3 (правило Саррюса)\n";
    cout << "4 — Розклад по рядку (метод Лапласа, рекурсія + OpenMP)\n";
    cout << "5 — Зведення до трикутної форми (метод Гауса)\n";

    int choice;
    cin >> choice;

    double det = 0.0;
    double start = omp_get_wtime();

    switch (choice) {
    case 1:
        det = matrix[0][0];
        break;
    case 2:
        det = matrix[0][0] * matrix[1][1] - matrix[0][1] * matrix[1][0];
        break;
    case 3:
        det = determinant3x3(matrix);
        break;
    case 4:
        det = determinantLaplace(matrix);
        break;
    case 5:
        det = determinantTriangular(matrix);
        break;
    default:
        cout << "Невірний вибір!" << endl;
        return 1;
    }

    double end = omp_get_wtime();
    cout << "\nДетермінант матриці = " << det << endl;
    cout << "Час виконання: " << (end - start) << " секунд\n";

    return 0;
}