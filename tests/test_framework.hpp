#pragma once

#include <cmath>
#include <exception>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace testfw {

struct TestCase {
    std::string name;
    std::function<void()> function;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(const std::string& name, std::function<void()> function) {
        registry().push_back(TestCase{name, std::move(function)});
    }
};

inline void fail(const char* file, int line, const std::string& message) {
    std::ostringstream oss;
    oss << file << ':' << line << ": " << message;
    throw std::runtime_error(oss.str());
}

inline int run_all() {
    int failed = 0;
    for (const auto& test : registry()) {
        try {
            test.function();
            std::cout << "[PASS] " << test.name << '\n';
        } catch (const std::exception& ex) {
            ++failed;
            std::cerr << "[FAIL] " << test.name << " - " << ex.what() << '\n';
        } catch (...) {
            ++failed;
            std::cerr << "[FAIL] " << test.name << " - unknown exception\n";
        }
    }
    std::cout << registry().size() - static_cast<std::size_t>(failed) << '/' << registry().size()
              << " tests passed\n";
    return failed == 0 ? 0 : 1;
}

} // namespace testfw

#define TESTFW_CONCAT_IMPL(a, b) a##b
#define TESTFW_CONCAT(a, b) TESTFW_CONCAT_IMPL(a, b)
#define TEST_CASE(name) \
    static void TESTFW_CONCAT(test_case_, __LINE__)(); \
    static ::testfw::Registrar TESTFW_CONCAT(test_registrar_, __LINE__)(name, TESTFW_CONCAT(test_case_, __LINE__)); \
    static void TESTFW_CONCAT(test_case_, __LINE__)()

#define EXPECT_TRUE(condition) \
    do { \
        if (!(condition)) { \
            ::testfw::fail(__FILE__, __LINE__, std::string("expected true: ") + #condition); \
        } \
    } while (false)

#define EXPECT_FALSE(condition) EXPECT_TRUE(!(condition))

#define EXPECT_EQ(left, right) \
    do { \
        const auto& lhs = (left); \
        const auto& rhs = (right); \
        if (!(lhs == rhs)) { \
            std::ostringstream oss; \
            oss << "expected equality: " << #left << " == " << #right; \
            ::testfw::fail(__FILE__, __LINE__, oss.str()); \
        } \
    } while (false)

#define EXPECT_NEAR(left, right, tolerance) \
    do { \
        const auto lhs = static_cast<double>(left); \
        const auto rhs = static_cast<double>(right); \
        const auto tol = static_cast<double>(tolerance); \
        if (std::fabs(lhs - rhs) > tol) { \
            std::ostringstream oss; \
            oss << "expected near: " << #left << " ~= " << #right << " (" << lhs << " vs " << rhs << ", tol=" << tol << ')'; \
            ::testfw::fail(__FILE__, __LINE__, oss.str()); \
        } \
    } while (false)

#define EXPECT_THROW(statement, exception_type) \
    do { \
        bool caught_expected = false; \
        try { \
            statement; \
        } catch (const exception_type&) { \
            caught_expected = true; \
        } catch (...) { \
            ::testfw::fail(__FILE__, __LINE__, std::string("unexpected exception type for: ") + #statement); \
        } \
        if (!caught_expected) { \
            ::testfw::fail(__FILE__, __LINE__, std::string("expected exception: ") + #exception_type); \
        } \
    } while (false)
