#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <vector>
#include <chrono>
#include <random>

using namespace std;

const int N = 5;

mutex mtx;
condition_variable cv;
vector<bool> used(N, false);

void pickup(int id) {
    unique_lock<mutex> lock(mtx);

    int left = id;
    int right = (id + 1) % N;

    cv.wait(lock, [&]() {
        return !used[left] && !used[right];
    });

    used[left] = used[right] = true;
}

void putdown(int id) {
    lock_guard<mutex> lock(mtx);

    int left = id;
    int right = (id + 1) % N;

    used[left] = used[right] = false;
    cv.notify_all();
}

void philosopher(int id) {
    mt19937 gen(random_device{}());
    uniform_int_distribution<int> dist(100, 200);

    for (int i = 0; i < 3; ++i) {
        cout << "Философ " << id << " думает.\n";
        this_thread::sleep_for(chrono::milliseconds(100 + rand() % 100));

        cout << "Философ " << id << " пытается взять вилку.\n";
        pickup(id);

        cout << "Философ " << id << " ест.\n";
        this_thread::sleep_for(chrono::milliseconds(100 + rand() % 100));
        
        putdown(id);
        cout << "Философ " << id << " закончил есть.\n";
    }
}

int main() {
    vector<thread> threads;
    for (int i = 0; i < N; i++) {
        threads.emplace_back(philosopher, i);
    }

    for (auto &t : threads) {
        t.join();
    }

    return 0;
}
