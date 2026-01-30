#include <iostream>
#include <algorithm>

class Box {
private:
    int* data;   // ★動的メモリ（new）→ Rule of 5 が必要

public:

    // ============================
    // ① 通常コンストラクタ
    // ============================
    Box() {
        data = new int[5];
        for (int i = 0; i < 5; i++) data[i] = i + 1;
        std::cout << "Normal Constructor: " << data << "\n";
    }

    // ============================
    // ② コピーコンストラクタ（deep copy）
    // ============================
    Box(const Box& other) {
        data = new int[5];
        std::copy(other.data, other.data + 5, data);
        std::cout << "Copy Constructor: new=" << data
                  << " copied from " << other.data << "\n";
    }

    // ============================
    // ③ move コンストラクタ（所有権移動）
    // ============================
    Box(Box&& other) noexcept {
        data = other.data;     // 所有権移動（アドレスだけ取る）
        other.data = nullptr;  // 元を無効化
        std::cout << "Move Constructor: moved " << data << "\n";
    }

    // ============================
    // ④ コピー代入演算子（deep copy）
    // ============================
    Box& operator=(const Box& other) {
        if (this == &other) return *this; // 自分自身チェック

        delete[] data;                     // 自分のデータを捨てる
        data = new int[5];                 // 新しく確保
        std::copy(other.data, other.data + 5, data);

        std::cout << "Copy Assignment: new=" << data
                  << " copied from " << other.data << "\n";

        return *this;
    }

    // ============================
    // ⑤ move 代入演算子（所有権移動）
    // ============================
    Box& operator=(Box&& other) noexcept {
        if (this == &other) return *this;

        delete[] data;              // 自分のデータを捨てる
        data = other.data;          // 所有権移動
        other.data = nullptr;       // 元を無効化

        std::cout << "Move Assignment: moved " << data << "\n";

        return *this;
    }

    // ============================
    // ⑥ デストラクタ（delete）
    // ============================
    ~Box() {
        std::cout << "Destructor: ";
        if (data)
            std::cout << "delete " << data << "\n";
        else
            std::cout << "(null, already moved)\n";

        delete[] data;
    }
};


// ================================
// メイン：全パターンを実行
// ================================
int main() {
    std::cout << "===== Normal Constructor =====\n";
    Box a;     // Normal

    std::cout << "\n===== Copy Constructor =====\n";
    Box b = a; // Copy

    std::cout << "\n===== Move Constructor =====\n";
    Box c = std::move(a); // Move（std::moveは“右辺値化”するだけ）

    std::cout << "\n===== Copy Assignment =====\n";
    Box d;
    d = b;     // Copy assignment

    std::cout << "\n===== Move Assignment =====\n";
    Box e;
    e = std::move(b); // Move assignment

    std::cout << "\n===== End Program =====\n";
}
