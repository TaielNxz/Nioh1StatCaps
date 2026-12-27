#pragma once

#include "diagnostic/MemoryReader.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace nioh::statcaps::test {

inline void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

// Sparse address space. Reads that leave a block fail, as an unmapped page would.
class FakeMemory final : public diagnostic::MemoryReader {
public:
    void map(std::uintptr_t address, std::size_t size) {
        blocks[address].resize(size);
    }

    template <typename Value>
    void write(std::uintptr_t address, const Value& value) {
        std::uint8_t* target = find(address, sizeof(value));
        require(target != nullptr, "Test wrote outside mapped memory");
        std::memcpy(target, &value, sizeof(value));
    }

    void unmap(std::uintptr_t address) { blocks.erase(address); }

    bool read(std::uintptr_t address, void* destination, std::size_t size) const noexcept override {
        const std::uint8_t* source = const_cast<FakeMemory*>(this)->find(address, size);
        if (source == nullptr) {
            return false;
        }
        std::memcpy(destination, source, size);
        if (afterRead) {
            afterRead(address);
        }
        return true;
    }

    std::function<void(std::uintptr_t)> afterRead;

private:
    std::uint8_t* find(std::uintptr_t address, std::size_t size) {
        auto block = blocks.upper_bound(address);
        if (block == blocks.begin()) {
            return nullptr;
        }
        --block;
        const std::size_t offset = address - block->first;
        if (offset > block->second.size() || size > block->second.size() - offset) {
            return nullptr;
        }
        return block->second.data() + offset;
    }

    std::map<std::uintptr_t, std::vector<std::uint8_t>> blocks;
};

inline int runTests(const std::vector<std::pair<const char*, void (*)()>>& tests) {
    int failures = 0;
    for (const auto& [name, test] : tests) {
        try {
            test();
            std::cout << "PASS " << name << "\n";
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "FAIL " << name << ": " << error.what() << "\n";
        }
    }
    return failures == 0 ? 0 : 1;
}

} // namespace nioh::statcaps::test
