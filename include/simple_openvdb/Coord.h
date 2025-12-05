// Copyright 2023 Simple OpenVDB Contributors
// SPDX-License-Identifier: Apache-2.0

/// @file Coord.h
/// @brief 3D坐标系统 - Simple OpenVDB的空间索引核心
///
/// 这个文件实现了3D整数坐标类，这是OpenVDB中最重要的概念之一。
/// 坐标用于将3D空间中的位置映射到树结构中的具体节点和体素。

#ifndef SIMPLE_OPENVDB_COORD_H
#define SIMPLE_OPENVDB_COORD_H

#include "Types.h"
#include <array>
#include <functional>

namespace simple_openvdb {

/// @brief 3D整数坐标类
/// @details 表示3D网格中的一个位置，支持负坐标
/// 这是OpenVDB架构中的核心类，所有的空间索引都基于它
class Coord {
public:
    /// @name 构造函数
    /// @{
    
    /// @brief 默认构造函数，初始化为原点(0,0,0)
    Coord() : mVec{{0, 0, 0}} {}
    
    /// @brief 构造函数，使用三个分量
    /// @param x X坐标
    /// @param y Y坐标  
    /// @param z Z坐标
    Coord(Int x, Int y, Int z) : mVec{{x, y, z}} {}
    
    /// @brief 拷贝构造函数
    Coord(const Coord& other) = default;
    
    /// @}
    
    /// @name 访问操作
    /// @{
    
    /// @brief 获取X坐标
    Int x() const { return mVec[0]; }
    
    /// @brief 获取Y坐标
    Int y() const { return mVec[1]; }
    
    /// @brief 获取Z坐标
    Int z() const { return mVec[2]; }
    
    /// @brief 通过索引访问坐标分量
    /// @param i 索引 (0=x, 1=y, 2=z)
    Int operator[](int i) const { 
        SIMPLE_ASSERT(i >= 0 && i < 3);
        return mVec[i]; 
    }
    
    /// @brief 通过索引修改坐标分量
    /// @param i 索引 (0=x, 1=y, 2=z)
    Int& operator[](int i) { 
        SIMPLE_ASSERT(i >= 0 && i < 3);
        return mVec[i]; 
    }
    
    /// @}
    
    /// @name 修改操作
    /// @{
    
    /// @brief 设置坐标值
    /// @param x 新的X坐标
    /// @param y 新的Y坐标
    /// @param z 新的Z坐标
    void reset(Int x, Int y, Int z) {
        mVec[0] = x;
        mVec[1] = y; 
        mVec[2] = z;
    }
    
    /// @brief 设置单个分量
    /// @param i 分量索引
    /// @param val 新值
    void setComponent(int i, Int val) {
        SIMPLE_ASSERT(i >= 0 && i < 3);
        mVec[i] = val;
    }
    
    /// @}
    
    /// @name 算术操作
    /// @{
    
    /// @brief 坐标相加
    Coord operator+(const Coord& other) const {
        return Coord(x() + other.x(), y() + other.y(), z() + other.z());
    }
    
    /// @brief 坐标相减
    Coord operator-(const Coord& other) const {
        return Coord(x() - other.x(), y() - other.y(), z() - other.z());
    }
    
    /// @brief 坐标取负
    Coord operator-() const {
        return Coord(-x(), -y(), -z());
    }
    
    /// @brief 坐标加法赋值
    Coord& operator+=(const Coord& other) {
        mVec[0] += other.mVec[0];
        mVec[1] += other.mVec[1];
        mVec[2] += other.mVec[2];
        return *this;
    }
    
    /// @brief 坐标减法赋值
    Coord& operator-=(const Coord& other) {
        mVec[0] -= other.mVec[0];
        mVec[1] -= other.mVec[1];
        mVec[2] -= other.mVec[2];
        return *this;
    }
    
    /// @brief 按分量偏移
    /// @param dx X方向偏移
    /// @param dy Y方向偏移
    /// @param dz Z方向偏移
    /// @return 偏移后的新坐标
    Coord offsetBy(Int dx, Int dy, Int dz) const {
        return Coord(x() + dx, y() + dy, z() + dz);
    }
    
    /// @}
    
    /// @name 比较操作
    /// @{
    
    /// @brief 坐标相等比较
    bool operator==(const Coord& other) const {
        return mVec[0] == other.mVec[0] && 
               mVec[1] == other.mVec[1] && 
               mVec[2] == other.mVec[2];
    }
    
    /// @brief 坐标不等比较
    bool operator!=(const Coord& other) const {
        return !(*this == other);
    }
    
    /// @brief 字典序比较 (用于std::map等容器)
    bool operator<(const Coord& other) const {
        if (mVec[0] != other.mVec[0]) return mVec[0] < other.mVec[0];
        if (mVec[1] != other.mVec[1]) return mVec[1] < other.mVec[1];
        return mVec[2] < other.mVec[2];
    }
    
    /// @}
    
    /// @name 空间操作工具
    /// @{
    
    /// @brief 计算坐标的最小分量
    Int minComponent() const {
        return std::min({x(), y(), z()});
    }
    
    /// @brief 计算坐标的最大分量
    Int maxComponent() const {
        return std::max({x(), y(), z()});
    }
    
    /// @brief 计算到原点的曼哈顿距离
    Int manhattanLength() const {
        return std::abs(x()) + std::abs(y()) + std::abs(z());
    }
    
    /// @}
    
    /// @name 节点定位工具 (核心算法)
    /// @{
    
    /// @brief 获取在指定Log2维度下的节点原点
    /// @param log2dim 节点的Log2维度
    /// @return 包含此坐标的节点的原点坐标
    /// @details 这是OpenVDB中的核心算法之一，用于将任意坐标映射到对应的节点
    Coord nodeOrigin(Index log2dim) const {
        // 通过位操作快速计算节点边界
        // 例如：log2dim=3时，节点大小为8，坐标15会映射到节点原点8
        const Int mask = ~((1 << log2dim) - 1);  // 创建掩码，清除低位
        return Coord(x() & mask, y() & mask, z() & mask);
    }
    
    /// @brief 获取在节点内的局部偏移
    /// @param log2dim 节点的Log2维度
    /// @return 在节点内的局部坐标 [0, 2^log2dim)
    Coord localOffset(Index log2dim) const {
        const Int mask = (1 << log2dim) - 1;  // 保留低位的掩码
        return Coord(x() & mask, y() & mask, z() & mask);
    }
    
    /// @brief 计算在节点内的线性索引
    /// @param log2dim 节点的Log2维度
    /// @return 线性索引 [0, 2^(3*log2dim))
    /// @details 将3D局部坐标转换为1D数组索引，使用Z-Y-X顺序
    Index localIndex(Index log2dim) const {
        const Coord local = localOffset(log2dim);
        const Index dim = 1 << log2dim;  // 节点的维度
        return static_cast<Index>(local.z() * dim * dim + local.y() * dim + local.x());
    }
    
    /// @}
    
    /// @name 调试和输出
    /// @{
    
    /// @brief 转换为字符串表示
    std::string str() const {
        return "(" + std::to_string(x()) + ", " + std::to_string(y()) + ", " + std::to_string(z()) + ")";
    }
    
    /// @}

private:
    /// 存储三个坐标分量的数组
    std::array<Int, 3> mVec;
};

/// @name 全局工具函数
/// @{

/// @brief 流输出操作符
inline std::ostream& operator<<(std::ostream& os, const Coord& coord) {
    os << coord.str();
    return os;
}

/// @brief 坐标的哈希函数 (用于std::unordered_map)
struct CoordHash {
    std::size_t operator()(const Coord& coord) const noexcept {
        // 简单但有效的哈希函数
        std::size_t h1 = std::hash<Int>{}(coord.x());
        std::size_t h2 = std::hash<Int>{}(coord.y());
        std::size_t h3 = std::hash<Int>{}(coord.z());
        
        // 组合哈希值
        return h1 ^ (h2 << 1) ^ (h3 << 2);
    }
};

/// @brief 计算两点间的轴对齐包围盒
/// @param a 第一个点
/// @param b 第二个点
/// @return 包围盒的最小点和最大点
inline std::pair<Coord, Coord> boundingBox(const Coord& a, const Coord& b) {
    Coord min_coord(
        std::min(a.x(), b.x()),
        std::min(a.y(), b.y()),  
        std::min(a.z(), b.z())
    );
    Coord max_coord(
        std::max(a.x(), b.x()),
        std::max(a.y(), b.y()),
        std::max(a.z(), b.z())
    );
    return {min_coord, max_coord};
}

/// @}

} // namespace simple_openvdb

// 为std::hash提供特化，使Coord可以作为std::unordered_map的key
namespace std {
    template<>
    struct hash<simple_openvdb::Coord> {
        std::size_t operator()(const simple_openvdb::Coord& coord) const noexcept {
            return simple_openvdb::CoordHash{}(coord);
        }
    };
}

#endif // SIMPLE_OPENVDB_COORD_H
