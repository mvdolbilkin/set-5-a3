#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <set>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <iomanip>

class HashFuncGen {
public:
    static uint32_t hash(const std::string& key, uint32_t seed = 0) {
        const char* data = key.data();
        int len = key.length();
        const int nblocks = len / 4;
        uint32_t h1 = seed;
        const uint32_t c1 = 0xcc9e2d51;
        const uint32_t c2 = 0x1b873593;

        const uint32_t* blocks = (const uint32_t*)(data);
        for (int i = 0; i < nblocks; i++) {
            uint32_t k1 = blocks[i];
            k1 *= c1;
            k1 = (k1 << 15) | (k1 >> 17);
            k1 *= c2;
            h1 ^= k1;
            h1 = (h1 << 13) | (h1 >> 19);
            h1 = h1 * 5 + 0xe6546b64;
        }

        const uint8_t* tail = (const uint8_t*)(data + nblocks * 4);
        uint32_t k1 = 0;
        switch (len & 3) {
        case 3: k1 ^= tail[2] << 16;
        case 2: k1 ^= tail[1] << 8;
        case 1: k1 ^= tail[0];
                k1 *= c1; k1 = (k1 << 15) | (k1 >> 17); k1 *= c2; h1 ^= k1;
        }

        h1 ^= len;
        h1 ^= h1 >> 16;
        h1 *= 0x85ebca6b;
        h1 ^= h1 >> 13;
        h1 *= 0xc2b2ae35;
        h1 ^= h1 >> 16;
        return h1;
    }
};

class RandomStreamGen {
    const std::string chars = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-";
    std::mt19937 rng;
    std::uniform_int_distribution<int> char_dist;
    std::uniform_int_distribution<int> len_dist;

public:
    RandomStreamGen() : 
        rng(std::random_device{}()), 
        char_dist(0, chars.size() - 1), 
        len_dist(5, 30) {}

    std::string next() {
        int length = len_dist(rng);
        std::string res;
        res.reserve(length);
        for (int i = 0; i < length; ++i) {
            res += chars[char_dist(rng)];
        }
        return res;
    }
};

class HyperLogLog {
    int b;
    int m;
    double alphaMM;
    std::vector<uint8_t> registers;

public:
    HyperLogLog(int b_bits = 12) : b(b_bits), m(1 << b_bits), registers(m, 0) {
        double alpha;
        switch (m) {
            case 16: alpha = 0.673; break;
            case 32: alpha = 0.697; break;
            case 64: alpha = 0.709; break;
            default: alpha = 0.7213 / (1 + 1.079 / m);
        }
        alphaMM = alpha * m * m;
    }

    void add(const std::string& s) {
        uint32_t x = HashFuncGen::hash(s);
        uint32_t j = x >> (32 - b);
        uint32_t w = x << b; 
        uint8_t rho = 1;
        
        if (w == 0) {
            rho = 32 - b + 1;
        } else {
            while ((w & 0x80000000) == 0) { 
                w <<= 1;
                rho++;
            }
        }

        if (rho > registers[j]) {
            registers[j] = rho;
        }
    }

    double estimate() const {
        double z_inv = 0.0;
        for (int val : registers) {
            z_inv += std::pow(2.0, -val);
        }
        double E = alphaMM / z_inv;
        if (E <= 2.5 * m) {
            int V = 0;
            for (int val : registers) if (val == 0) V++;
            if (V > 0) {
                E = m * std::log((double)m / V);
            }
        }
        return E;
    }
};

class BitPackedArray {
    std::vector<uint32_t> data;
    int bits_per_item;
    int size;

public:
    BitPackedArray(int count, int bits) : size(count), bits_per_item(bits) {
        int total_bits = count * bits;
        data.resize((total_bits + 31) / 32, 0);
    }

    void set(int index, uint8_t value) {
        int bit_index = index * bits_per_item;
        int word_index = bit_index / 32;
        int bit_offset = bit_index % 32;
        uint32_t mask = ((1 << bits_per_item) - 1);
        data[word_index] &= ~(mask << bit_offset);
        data[word_index] |= (uint32_t(value) << bit_offset);
        if (bit_offset + bits_per_item > 32) {
            int overflow = (bit_offset + bits_per_item) - 32;
            data[word_index + 1] &= ~((1 << overflow) - 1);
            data[word_index + 1] |= (value >> (bits_per_item - overflow));
        }
    }

    uint8_t get(int index) const {
        int bit_index = index * bits_per_item;
        int word_index = bit_index / 32;
        int bit_offset = bit_index % 32;

        uint32_t mask = ((1 << bits_per_item) - 1);
        uint32_t value = (data[word_index] >> bit_offset) & mask;
        if (bit_offset + bits_per_item > 32) {
            int overflow = (bit_offset + bits_per_item) - 32;
            value |= (data[word_index + 1] & ((1 << overflow) - 1)) << (bits_per_item - overflow);
        }
        return (uint8_t)value;
    }
    
    size_t size_in_bytes() const {
        return data.size() * sizeof(uint32_t);
    }
};

class CompactHyperLogLog {
    int b;
    int m;
    double alphaMM;
    BitPackedArray registers;

public:
    CompactHyperLogLog(int b_bits = 12) 
        : b(b_bits), m(1 << b_bits), registers(m, 5) {
        
        double alpha;
        switch (m) {
            case 16: alpha = 0.673; break;
            case 32: alpha = 0.697; break;
            case 64: alpha = 0.709; break;
            default: alpha = 0.7213 / (1 + 1.079 / m);
        }
        alphaMM = alpha * m * m;
    }

    void add(const std::string& s) {
        uint32_t x = HashFuncGen::hash(s);
        uint32_t j = x >> (32 - b);
        uint32_t w = x << b; 
        uint8_t rho = 1;
        
        if (w == 0) {
            rho = 32 - b + 1;
        } else {
            while ((w & 0x80000000) == 0) { 
                w <<= 1;
                rho++;
            }
        }
        if (rho > 31) rho = 31;

        if (rho > registers.get(j)) {
            registers.set(j, rho);
        }
    }

    double estimate() const {
        double z_inv = 0.0;
        for (int i = 0; i < m; ++i) {
            uint8_t val = registers.get(i);
            z_inv += std::pow(2.0, -val);
        }
        double E = alphaMM / z_inv;

        if (E <= 2.5 * m) {
            int V = 0;
            for (int i = 0; i < m; ++i) {
                if (registers.get(i) == 0) V++;
            }
            if (V > 0) {
                E = m * std::log((double)m / V);
            }
        }
        return E;
    }
    size_t memory_usage() const {
        return registers.size_in_bytes();
    }
};

int main() {
    const int NUM_RUNS = 50;         
    const int STREAM_SIZE = 100000;  
    const int STEPS = 20;            
    const int B_BITS = 12;           
    
    int chunk_size = STREAM_SIZE / STEPS;
    std::ofstream csv_file("hll_results.csv");
    if (!csv_file.is_open()) { std::cerr << "Error opening file!" << std::endl; return 1; }

    csv_file << "RunID,StepPercent,TrueCount,Estimate,Error" << std::endl;

    for (int run = 0; run < NUM_RUNS; ++run) {
        HyperLogLog hll(B_BITS);
        std::set<std::string> unique_elements;
        RandomStreamGen gen;

        for (int step = 1; step <= STEPS; ++step) {
            for (int i = 0; i < chunk_size; ++i) {
                std::string s = gen.next();
                hll.add(s);
                unique_elements.insert(s);
            }
            double est = hll.estimate();
            size_t true_count = unique_elements.size();
            double error_percent = std::abs(est - (double)true_count) / true_count * 100.0;

            csv_file << run << "," << (step * 100 / STEPS) << "," << true_count << "," 
                     << std::fixed << std::setprecision(2) << est << "," << error_percent << std::endl;
        }
    }
    csv_file.close();
    std::cout << "Standard results saved to 'hll_results.csv'." << std::endl;
    std::ofstream compact_csv("compact_hll_results.csv");
    if (!compact_csv.is_open()) { std::cerr << "Error opening compact file!" << std::endl; return 1; }
    compact_csv << "RunID,StepPercent,TrueCount,Estimate,Error" << std::endl;
    CompactHyperLogLog demo(B_BITS);
    std::cout << "Memory Usage: Standard=" << (1<<B_BITS) << " bytes, Compact=" << demo.memory_usage() << " bytes" << std::endl;

    for (int run = 0; run < NUM_RUNS; ++run) {
        CompactHyperLogLog hll(B_BITS);
        std::set<std::string> unique_elements;
        RandomStreamGen gen;
        for (int step = 1; step <= STEPS; ++step) {
            for (int i = 0; i < chunk_size; ++i) {
                std::string s = gen.next();
                hll.add(s);
                unique_elements.insert(s);
            }
            double est = hll.estimate();
            size_t true_count = unique_elements.size();
            double error_percent = std::abs(est - (double)true_count) / true_count * 100.0;

            compact_csv << run << "," << (step * 100 / STEPS) << "," << true_count << "," 
                        << std::fixed << std::setprecision(2) << est << "," << error_percent << std::endl;
        }
    }
    compact_csv.close();
    std::cout << "Compact results saved to 'compact_hll_results.csv'." << std::endl;

    return 0;
}
