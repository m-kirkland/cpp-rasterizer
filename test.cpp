#include <iostream>
#include <future>
#include <thread>
#include <chrono>

int fetchData(int id) {
    std::this_thread::sleep_for(std::chrono::seconds(2)); // Simulate work
    return id * 10;
}

int main() {
    // Launch asynchronously on a new thread
    std::future<int> resultFuture = std::async(std::launch::async, fetchData, 5);

    std::cout << "Doing other work on the main thread...\n";

    // .get() blocks until the result is ready, then returns it (or rethrows exceptions)
    int result = resultFuture.get(); 
    std::cout << "Result: " << result << "\n";

    return 0;
}
