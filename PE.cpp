#include <iostream>
#include <vector>
#include <string>
#include <thread>
#include <mutex>
#include <algorithm>
#include <chrono>
#include <random>

using namespace std;

struct Student {
    string fio;
    string faculty;
    string group;
    char gender; 
    string exercise;
    int repetitions;
};


vector<Student> data;
mutex result_mutex;

vector<Student> generateData(size_t size) {
    vector<Student> students;
    vector<string> faculties = {"F", "A", "B"};
    vector<string> exercises = {"U", "Run", "Jump"};
    random_device rd;
    mt19937 gen(rd());
    uniform_int_distribution<> rep_dist(10, 100);
    uniform_int_distribution<> fac_dist(0, faculties.size() - 1);
    uniform_int_distribution<> ex_dist(0, exercises.size() - 1);
    uniform_int_distribution<> gender_dist(0, 1);

    for (size_t i = 0; i < size; ++i) {
        Student s;
        s.fio = "Student_" + to_string(i);
        s.faculty = faculties[fac_dist(gen)];
        s.group = "G" + to_string(i % 10);
        s.gender = gender_dist(gen) ? 'M' : 'F';
        s.exercise = exercises[ex_dist(gen)];
        s.repetitions = rep_dist(gen);
        students.push_back(s);
    }
    return students;
}


vector<Student> filterStudents(const vector<Student>& src,
                               const string& faculty,
                               const string& exercise,
                               char gender) {
                                
    vector<Student> result;
    for (const auto& s : src) {
        if (s.faculty == faculty &&
            s.exercise == exercise &&
            s.gender == gender) {
            result.push_back(s);
        }
    }
    return result;
}


void singleThreadProcessing(const vector<Student>& src,
                            const string& faculty,
                            const string& exercise) {

    auto men = filterStudents(src, faculty, exercise, 'M');
    auto women = filterStudents(src, faculty, exercise, 'F');

    auto cmp = [](const Student& a, const Student& b) {
        return a.repetitions > b.repetitions;
    };

    sort(men.begin(), men.end(), cmp);
    sort(women.begin(), women.end(), cmp);

    cout << "\n--- SINGLE THREAD RESULT ---\n";

    cout << "\nTOP-5 MEN:\n";
    for (size_t i = 0; i < 5; i++)
        cout << men[i].fio << " - " << men[i].repetitions << endl;

    cout << "\nTOP-5 WOMEN:\n";
    for (size_t i = 0; i < 5; i++)
        cout << women[i].fio << " - " << women[i].repetitions << endl;
}


void threadedFilter(const vector<Student>& src,
                    vector<Student>& dst,
                    const string& faculty,
                    const string& exercise,
                    char gender,
                    size_t start,
                    size_t end) {

    vector<Student> local;
    for (size_t i = start; i < end; ++i) {
        if (src[i].faculty == faculty &&
            src[i].exercise == exercise &&
            src[i].gender == gender) {
            local.push_back(src[i]);
        }
    }

    lock_guard<mutex> lock(result_mutex);
    dst.insert(dst.end(), local.begin(), local.end());
}


int main() {
    size_t dataSize = 1000000;
    size_t threadCount = 4;

    string faculty = "F";
    string exercise = "U";

    data = generateData(dataSize);

    // Однопоточная
    auto start = chrono::high_resolution_clock::now();
    singleThreadProcessing(data, faculty, exercise);
    auto end = chrono::high_resolution_clock::now();

    cout << "\nSingle-thread time: "
         << chrono::duration_cast<chrono::milliseconds>(end - start).count()
         << " ms\n";

    // Многопоточная
    vector<Student> men, women;
    vector<thread> threads;
    size_t block = data.size() / threadCount;

    start = chrono::high_resolution_clock::now();

    for (size_t i = 0; i < threadCount; ++i) {
        size_t begin = i * block;
        size_t finish = (i == threadCount - 1) ? data.size() : begin + block;

        threads.emplace_back(threadedFilter, cref(data), ref(men),
                             faculty, exercise, 'M', begin, finish);
        threads.emplace_back(threadedFilter, cref(data), ref(women),
                             faculty, exercise, 'F', begin, finish);
    }

    for (auto& t : threads)
        t.join();

    auto cmp = [](const Student& a, const Student& b) {
        return a.repetitions > b.repetitions;
    };

    sort(men.begin(), men.end(), cmp);
    sort(women.begin(), women.end(), cmp);

    end = chrono::high_resolution_clock::now();

    cout << "\n--- MULTI THREAD RESULT ---\n";

    cout << "\nTOP-5 MEN:\n";
    for (size_t i = 0; i < min<size_t>(5, men.size()); ++i)
        cout << men[i].fio << " - " << men[i].repetitions << endl;

    cout << "\nTOP-5 WOMEN:\n";
    for (size_t i = 0; i < min<size_t>(5, women.size()); ++i)
        cout << women[i].fio << " - " << women[i].repetitions << endl;

    cout << "\nMulti-thread time: "
         << chrono::duration_cast<chrono::milliseconds>(end - start).count()
         << " ms\n";

    return 0;
}
