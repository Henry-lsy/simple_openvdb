// Copyright 2023 Simple OpenVDB Contributors
// SPDX-License-Identifier: Apache-2.0

/// @file Types.h
/// @brief 基础类型定义 - Simple OpenVDB的核心类型系统
/// 
/// 这个文件定义了Simple OpenVDB中使用的基础类型，简化了OpenVDB的类型系统
/// 但保留了其核心设计思想。

#ifndef SIMPLE_OPENVDB_TYPES_H
#define SIMPLE_OPENVDB_TYPES_H

#include <cstdint>
#include <memory>
#include <string>
#include <iostream>

namespace simple_openvdb {

/// @name 基础数值类型
/// @{

/// 索引类型 - 用于数组下标和计数
using Index = std::uint32_t;

/// 64位索引类型 - 用于大数据量计数
using Index64 = std::uint64_t;

/// 有符号索引类型 - 用于可以为负的索引
using Int = std::int32_t;

/// 64位有符号整数
using Int64 = std::int64_t;

/// 单精度浮点数 - 默认的值类型
using Real = float;

/// @}

/// @name 智能指针类型
/// @{

/// 共享指针的简化版本
template<typename T>
using SharedPtr = std::shared_ptr<T>;

/// 唯一指针的简化版本  
template<typename T>
using UniquePtr = std::unique_ptr<T>;

/// @}

/// @name 字符串类型
/// @{

/// 名称类型
using Name = std::string;

/// @}

/// @name 数学常量和工具
/// @{

/// @brief 获取类型的零值
/// @details 这是一个模板函数，为不同类型提供合适的零值
template<typename T>
constexpr T zeroVal() { return T(0); }

/// @brief 检查两个浮点数是否近似相等
/// @param a 第一个数
/// @param b 第二个数  
/// @param tolerance 容差
template<typename T>
bool isApproxEqual(const T& a, const T& b, const T& tolerance = T(1e-6)) {
    return std::abs(a - b) <= tolerance;
}

/// @}

/// @name 调试和异常处理
/// @{

/// @brief 简化的断言宏
/// @details 在Debug模式下检查条件，Release模式下忽略
#ifdef NDEBUG
    #define SIMPLE_ASSERT(condition) ((void)0)
#else
    #define SIMPLE_ASSERT(condition) \
        do { \
            if (!(condition)) { \
                std::cerr << "Assertion failed: " #condition \
                         << " at " << __FILE__ << ":" << __LINE__ << std::endl; \
                std::abort(); \
            } \
        } while(0)
#endif

/// @brief 简单的异常类
class Exception : public std::runtime_error {
public:
    explicit Exception(const std::string& msg) : std::runtime_error(msg) {}
};

/// @brief 类型错误异常
class TypeError : public Exception {
public:
    explicit TypeError(const std::string& msg) : Exception("Type Error: " + msg) {}
};

/// @brief 索引越界异常
class IndexError : public Exception {
public:
    explicit IndexError(const std::string& msg) : Exception("Index Error: " + msg) {}
};

/// @}

/// @name 编译时常量和配置
/// @{

/// @brief 默认的叶子节点Log2维度 (8³ = 512个voxel)
static constexpr Index DEFAULT_LEAF_LOG2DIM = 3;

/// @brief 默认的内部节点Log2维度 (16³ = 4096个子节点)  
static constexpr Index DEFAULT_INTERNAL_LOG2DIM = 4;

/// @}

/// @name 类型萃取工具
/// @{

/// @brief 获取类型的字符串名称
/// @details 简化版本的类型名称获取，主要用于调试
template<typename T>
std::string typeNameAsString() {
    if (std::is_same_v<T, float>) return "float";
    if (std::is_same_v<T, double>) return "double";
    if (std::is_same_v<T, int>) return "int";
    if (std::is_same_v<T, bool>) return "bool";
    return "unknown";
}

/// @brief 检查类型是否可以转换
/// @details 简化的类型转换检查
template<typename From, typename To>
struct CanConvertType {
    static constexpr bool value = std::is_convertible_v<From, To>;
};

/// @}

} // namespace simple_openvdb

#endif // SIMPLE_OPENVDB_TYPES_H
