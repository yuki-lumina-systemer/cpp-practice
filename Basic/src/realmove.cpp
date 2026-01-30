#include <iostream>
#include <algorithm>
#include <string>
#include <vector>

class MyBuffer {
private:
    int* data;
    size_t size;
public:
    MyBuffer(size_t s = 0)
        : size(s)
    {
        if (size > 0) {
            data = new int[size];
            std::fill(data, data + size, 0);
        } else {
            data = nullptr;
        }
        std::cout << "Ctor (" << size << ")\n";
    }
    ~MyBuffer() {
        std::cout << "Dtor (" << size << ") ";
        if(data) std::cout << "delete[]\n";
        else std::cout << "(null)\n";
        delete[] data;
    }
    MyBuffer(const MyBuffer&) = delete;
    MyBuffer& operator=(const MyBuffer&) = delete;

    MyBuffer(MyBuffer&& other) noexcept 
        : data(other.data), size(other.size)
    {
        other.data = nullptr;
        other.size = 0;
        std::cout << "Move Ctor\n";
    }
    MyBuffer& operator=(MyBuffer&& other) noexcept {
        if(this != &other) {
            delete[] data;
            data = other.data;
            size = other.size;
            other.data = nullptr;
            other.size = 0;
        }
        std::cout << "Move =\n";
        return *this;
    }
    void fill(int v) {
        if(data)
            std::fill(data, data + 5, v);
    }
    void print(const char* tag) const {
        std::cout << tag << "buffer(size=" << size << ", addr=" << data << ")\n";
    }
};

class BufferManager {
private:
    std::vector<MyBuffer> buffers;
public:
    void add(MyBuffer buf) {
        std::cout << "[Manager] push_back\n";
        buffers.push_back(std::move(buf));
    }
    void show() {
        std::cout << "[Manager] has " << buffers.size() << "buffers\n";
    }
};

class logger {
private:
    std::string msg;
public:
    logger(const std::string& s) :msg(s) {
        std::cout << "[Log start]" << msg << "\n";
    }
    ~logger() {
        std::cout << "[Log end]" << msg << "\n";
    }
};

class Processor {
public:
    MyBuffer process(MyBuffer buf) {
        std::cout << "[Processor] processing...\n";
        buf.fill(9);
        return buf;
    }
};


int main() {
    logger lg("Main block");
    BufferManager mgr;
    Processor proc;
    std::cout << "\nCreat Buffer\n";
    MyBuffer a(5);
    std::cout << "\n Process buffer a (return move)\n";
    MyBuffer b = proc.process(std::move(a));
    std::cout << "\n Add to manager\n";
    mgr.add(std::move(b));
    std::cout << "\nCreat more buffer\n";
    for(int i = 0; i < 3; i++) {
        mgr.add(MyBuffer(3));
    }
    std::cout << "\nSummary\n";
    mgr.show();
    std::cout << "\nend of main\n";
    return 0;
}
