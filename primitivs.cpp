#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <semaphore>
#include <barrier>
#include <atomic>
#include <chrono>
#include <random>
#include <functional>
#include <iomanip>
#include <condition_variable>

using namespace std;


const int NUM_THREADS = 8;
const int OPS_PER_THREAD = 10000;


string shared_buffer;      
vector<char> safe_buffer;  
atomic<int> atomic_idx{0}; // Атомарный индекс для Barrier


char getRandomChar() {
    static thread_local mt19937 gen(random_device{}());
    uniform_int_distribution<int> dist(33, 126);
    return static_cast<char>(dist(gen));
}

// 1. Mutex
mutex g_mutex;

// 2. Semaphore 
counting_semaphore<1> g_sem(1);

// 3. SpinLock 
class SpinLock {
    atomic_flag flag = ATOMIC_FLAG_INIT;
public:
    void lock() {
        while (flag.test_and_set(memory_order_acquire)); 
    }
    void unlock() {
        flag.clear(memory_order_release);
    }
};
SpinLock g_spinlock;

// 4. SpinWait (Busy Wait + Yield)
class SpinWait {
    atomic_flag flag = ATOMIC_FLAG_INIT;
public:
    void lock() {
        while (flag.test_and_set(memory_order_acquire)) {
            this_thread::yield(); // Отдаем квант времени
        }
    }
    void unlock() {
        flag.clear(memory_order_release);
    }
};
SpinWait g_spinwait;

// 5. Monitor (Mutex + CV)
class Monitor {
    mutex mtx;
    condition_variable cv;
    bool busy = false;
public:
    void enter() {
        unique_lock<mutex> lk(mtx);
        while (busy) cv.wait(lk);
        busy = true;
    }
    void exit() {
        lock_guard<mutex> lk(mtx);
        busy = false;
        cv.notify_one();
    }
};
Monitor g_monitor;

// 6. Barrier
barrier sync_barrier(NUM_THREADS);

barrier start_barrier(NUM_THREADS);


// Базовая нагрузка для Mutex/Spin/Monitor
template <typename LockType>
void workerLockBased(LockType& lock) {
    start_barrier.arrive_and_wait(); // Ждем старта
    for (int i = 0; i < OPS_PER_THREAD; ++i) {
        lock.lock();
        shared_buffer += getRandomChar(); // Критическая секция
        lock.unlock();
    }
}

// Специализация для Монитора (у него методы enter/exit)
void workerMonitor() {
    start_barrier.arrive_and_wait();
    for (int i = 0; i < OPS_PER_THREAD; ++i) {
        g_monitor.enter();
        shared_buffer += getRandomChar();
        g_monitor.exit();
    }
}

// Специализация для Семафора (acquire/release)
void workerSemaphore() {
    start_barrier.arrive_and_wait();
    for (int i = 0; i < OPS_PER_THREAD; ++i) {
        g_sem.acquire();
        shared_buffer += getRandomChar();
        g_sem.release();
    }
}

// Специализация для Barrier
// ВАЖНО: Barrier не защищает от гонки данных при записи в одну ячейку.
// Поэтому каждый поток пишет в СВОЙ уникальный слот (через atomic_idx),
// но ждет остальных перед следующей итерацией.
void workerBarrierTest() {
    start_barrier.arrive_and_wait();
    for (int i = 0; i < OPS_PER_THREAD; ++i) {
        // Имитация работы (безопасная запись)
        int idx = atomic_idx.fetch_add(1, memory_order_relaxed);
        safe_buffer[idx] = getRandomChar(); 
        
        // СИНХРОНИЗАЦИЯ: Никто не начнет следующий шаг, пока все не закончат текущий
        sync_barrier.arrive_and_wait();
    }
}

// StopWatch
void runBenchmark(const string& name, function<void()> func) {
    // Сброс состояния
    shared_buffer.clear();
    shared_buffer.reserve(NUM_THREADS * OPS_PER_THREAD);
    
    // Для барьера готовим отдельный буфер
    safe_buffer.assign(NUM_THREADS * OPS_PER_THREAD, 0);
    atomic_idx = 0;

    vector<thread> threads;
    auto start = chrono::high_resolution_clock::now();

    for (int i = 0; i < NUM_THREADS; ++i) {
        threads.emplace_back(func);
    }

    for (auto& t : threads) t.join();

    auto end = chrono::high_resolution_clock::now();
    chrono::duration<double, milli> elapsed = end - start;

    double ops_sec = (NUM_THREADS * OPS_PER_THREAD) / (elapsed.count() / 1000.0);
    
    cout << left << setw(12) << name 
              << "| Time: " << setw(8) << elapsed.count() << " ms "
              << "| Ops/Sec: " << fixed << setprecision(0) << ops_sec 
              << endl;
}

int main() {
    cout << "=== Sync Primitives Benchmark ===\n";
    cout << "Threads: " << NUM_THREADS << " | Ops/Thread: " << OPS_PER_THREAD << "\n\n";

    // Обертки для унификации вызова
    auto runMutex = []() { workerLockBased(g_mutex); };
    auto runSpinlock = []() { workerLockBased(g_spinlock); };
    auto runSpinwait = []() { workerLockBased(g_spinwait); };

    runBenchmark("SpinLock", runSpinlock);
    runBenchmark("SpinWait", runSpinwait);
    runBenchmark("Mutex", runMutex);
    runBenchmark("Semaphore", workerSemaphore);
    runBenchmark("Monitor", workerMonitor);
    runBenchmark("Barrier", workerBarrierTest);

    return 0;
}
