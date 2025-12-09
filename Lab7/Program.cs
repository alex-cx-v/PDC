using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Threading;

namespace Lab7
{
    class Program
    {
        static void Main(string[] args)
        {
            Console.OutputEncoding = System.Text.Encoding.UTF8;

            Console.WriteLine("Введіть кількість бджіл:");
            // Зчитування кількості бджіл без перевірки на помилки
            int n = int.Parse(Console.ReadLine());

            Console.WriteLine("Введіть місткість горщика (H):");
            int h = int.Parse(Console.ReadLine());

            Console.WriteLine("Оберіть режим (1 - Семафори, 2 - Монітори):");
            string choice = Console.ReadLine();

            if (choice == "1")
            {
                Console.WriteLine("--- Запуск через СЕМАФОРИ ---");
                LabSemaphores lab1 = new LabSemaphores(n, h);
                lab1.Start();
            }
            else
            {
                Console.WriteLine("--- Запуск через МОНІТОРИ ---");
                LabMonitors lab2 = new LabMonitors(n, h);
                lab2.Start();
            }
        }
    }

    // --- Частина 1: Реалізація через Семафори ---
    class LabSemaphores
    {
        private int beesCount;
        private int maxHoney;
        private int currentHoney = 0;

        // Семафор для забезпечення взаємного виключення (аналог м'ютекса)
        private SemaphoreSlim access = new SemaphoreSlim(1, 1);
        // Семафор для синхронізації ведмедя (початковий стан 0 - очікування)
        private SemaphoreSlim bearSleep = new SemaphoreSlim(0, 1);
        // Семафор для контролю вільного місця в горщику (ініціалізується розміром H)
        private SemaphoreSlim emptySpots;

        public LabSemaphores(int n, int h)
        {
            beesCount = n;
            maxHoney = h;
            emptySpots = new SemaphoreSlim(h, h);
        }

        public void Start()
        {
            Thread bear = new Thread(Bear);
            bear.Start();

            for (int i = 0; i < beesCount; i++)
            {
                Thread bee = new Thread(Bee);
                // Передача ідентифікатора бджоли у потік
                bee.Start(i + 1);
            }
        }

        void Bee(object obj)
        {
            int id = (int)obj;
            while (true)
            {
                // Імітація часу, необхідного для збору меду
                Thread.Sleep(500);

                // Очікування дозволу на додавання меду (вільного місця)
                emptySpots.Wait();
                // Вхід у критичну секцію
                access.Wait();

                currentHoney++;
                Console.WriteLine($"Бджола {id} принесла мед. Горщик: {currentHoney}/{maxHoney}");

                bool isFull = (currentHoney == maxHoney);

                // Вихід із критичної секції
                access.Release();

                if (isFull)
                {
                    Console.WriteLine($"Бджола {id} бачить повний горщик і будить ведмедя!");
                    // Сигнал потоку ведмедя про готовність горщика
                    bearSleep.Release();
                }
            }
        }

        void Bear()
        {
            while (true)
            {
                // Потік ведмедя блокується до отримання сигналу
                bearSleep.Wait();

                Console.WriteLine("ВЕДМІДЬ: Прокинувся і їсть весь мед!");
                Thread.Sleep(1000);

                // Блокування доступу до змінної перед зміною
                access.Wait();
                currentHoney = 0;
                Console.WriteLine("ВЕДМІДЬ: З'їв усе. Спить.");
                access.Release();

                // Відкриття доступу до горщика (звільнення H слотів семафора)
                emptySpots.Release(maxHoney);
            }
        }
    }

    // --- Частина 2: Реалізація через Монітори ---
    class LabMonitors
    {
        private int beesCount;
        private int maxHoney;
        private int currentHoney = 0;
        // Об'єкт синхронізації для блоку lock
        private object locker = new object();

        public LabMonitors(int n, int h)
        {
            beesCount = n;
            maxHoney = h;
        }

        public void Start()
        {
            Thread bear = new Thread(Bear);
            bear.Start();

            for (int i = 0; i < beesCount; i++)
            {
                Thread bee = new Thread(Bee);
                bee.Start(i + 1);
            }
        }

        void Bee(object obj)
        {
            int id = (int)obj;
            while (true)
            {
                Thread.Sleep(500);

                lock (locker)
                {
                    // Якщо горщик заповнений, потік переходить у стан очікування
                    while (currentHoney >= maxHoney)
                    {
                        Monitor.Wait(locker);
                    }

                    currentHoney++;
                    Console.WriteLine($"[Монітор] Бджола {id} поклала мед. {currentHoney}/{maxHoney}");

                    // Перевірка умови заповнення
                    if (currentHoney == maxHoney)
                    {
                        Console.WriteLine($"[Монітор] Бджола {id} будить ведмедя.");
                        // Відправка сигналу потоку, що очікує (ведмедю)
                        Monitor.Pulse(locker);
                    }
                }
            }
        }

        void Bear()
        {
            while (true)
            {
                lock (locker)
                {
                    // Доки умова не виконана (горщик не повний), потік чекає
                    while (currentHoney < maxHoney)
                    {
                        Monitor.Wait(locker);
                    }

                    Console.WriteLine("ВЕДМІДЬ: Їсть мед...");
                    Thread.Sleep(1000);
                    currentHoney = 0;
                    Console.WriteLine("ВЕДМІДЬ: Знову спить.");

                    // Сповіщення всіх потоків (бджіл) про зміну стану
                    Monitor.PulseAll(locker);
                }
            }
        }
    }
}