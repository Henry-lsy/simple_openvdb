// Copyright 2023 Simple OpenVDB Contributors  
// SPDX-License-Identifier: Apache-2.0

/// @file LeafNode.h
/// @brief 叶子节点 - Simple OpenVDB的数据存储单元
///
/// 叶子节点是树结构的底层，直接存储体素(voxel)数据。
/// 这是OpenVDB中最重要的数据结构之一，负责实际的数据存储。

#ifndef SIMPLE_OPENVDB_LEAFNODE_H
#define SIMPLE_OPENVDB_LEAFNODE_H

#include "Types.h"
#include "Coord.h"
#include <vector>
#include <bitset>
#include <algorithm>

namespace simple_openvdb {

/// @brief 叶子节点类模板
/// @tparam ValueT 存储的值类型 (如float, int等)
/// @tparam Log2Dim 节点的Log2维度 (默认3，表示8³=512个体素)
///
/// @details 
/// 叶子节点存储实际的体素数据，每个节点覆盖一个固定大小的3D区域。
/// 使用两个数组：一个存储值，一个存储活跃状态位掩码。
template<typename ValueT, Index Log2Dim = DEFAULT_LEAF_LOG2DIM>
class LeafNode {
public:
    /// @name 类型定义
    /// @{
    
    using ValueType = ValueT;
    using Ptr = SharedPtr<LeafNode>;
    
    /// 叶子节点类型 (指向自己，用于模板推导)
    using LeafNodeType = LeafNode<ValueT, Log2Dim>;
    
    /// @}
    
    /// @name 编译时常量
    /// @{
    
    /// Log2维度 (OpenVDB风格的常量命名)
    static constexpr Index LOG2DIM = Log2Dim;
    
    /// 总Log2维度 (对于叶子节点，等于LOG2DIM)
    static constexpr Index TOTAL = Log2Dim;
    
    /// 一维的体素数量 (2^Log2Dim)
    static constexpr Index DIM = 1 << Log2Dim;
    
    /// 总体素数量 (2^(3*Log2Dim))
    static constexpr Index NUM_VALUES = 1 << (3 * Log2Dim);
    
    /// 节点在树中的层级 (叶子节点为0)
    static constexpr Index LEVEL = 0;
    
    /// @}

private:
    /// @name 内部数据结构
    /// @{
    
    /// 体素值数组 - 存储实际的数据值
    std::vector<ValueType> mValues;
    
    /// 活跃状态位掩码 - 每个位表示对应体素是否活跃
    /// 活跃体素参与计算，非活跃体素通常表示空区域或背景
    std::bitset<NUM_VALUES> mActiveMask;
    
    /// 节点在世界空间中的原点坐标
    Coord mOrigin;
    
    /// @}

public:
    /// @name 构造和析构
    /// @{
    
    /// @brief 默认构造函数
    LeafNode() : mValues(NUM_VALUES), mOrigin(0, 0, 0) {
        // 默认所有值都是零值，所有体素都不活跃
        std::fill(mValues.begin(), mValues.end(), zeroVal<ValueType>());
    }
    
    /// @brief 构造函数，指定原点坐标和初始值
    /// @param origin 节点原点坐标
    /// @param fillValue 填充值
    /// @param active 是否将所有体素设为活跃
    explicit LeafNode(const Coord& origin, 
                     const ValueType& fillValue = zeroVal<ValueType>(),
                     bool active = false) 
        : mValues(NUM_VALUES, fillValue)
        , mOrigin(origin) 
    {
        if (active) {
            mActiveMask.set();  // 设置所有位为1
        }
        // 确保原点坐标对齐到节点边界
        mOrigin = origin.nodeOrigin(LOG2DIM);
    }
    
    /// @brief 拷贝构造函数
    LeafNode(const LeafNode& other) = default;
    
    /// @brief 移动构造函数
    LeafNode(LeafNode&& other) noexcept = default;
    
    /// @brief 赋值操作符
    LeafNode& operator=(const LeafNode& other) = default;
    
    /// @brief 移动赋值操作符
    LeafNode& operator=(LeafNode&& other) noexcept = default;
    
    /// @}
    
    /// @name 基本信息查询
    /// @{
    
    /// @brief 获取节点原点坐标
    const Coord& origin() const { return mOrigin; }
    
    /// @brief 获取节点维度
    static constexpr Index dim() { return DIM; }
    
    /// @brief 获取节点层级
    static constexpr Index getLevel() { return LEVEL; }
    
    /// @brief 检查节点是否为空 (所有体素都不活跃)
    bool empty() const {
        return mActiveMask.none();
    }
    
    /// @brief 检查节点是否已满 (所有体素都活跃)
    bool full() const {
        return mActiveMask.all();
    }
    
    /// @brief 获取活跃体素的数量
    Index activeVoxelCount() const {
        return static_cast<Index>(mActiveMask.count());
    }
    
    /// @brief 获取非活跃体素的数量  
    Index inactiveVoxelCount() const {
        return NUM_VALUES - activeVoxelCount();
    }
    
    /// @}
    
    /// @name 坐标转换工具
    /// @{
    
    /// @brief 检查世界坐标是否在此节点范围内
    /// @param xyz 世界坐标
    /// @return 如果坐标在节点范围内返回true
    bool isInside(const Coord& xyz) const {
        const Coord local = xyz - mOrigin;
        return local.x() >= 0 && local.x() < static_cast<Int>(DIM) &&
               local.y() >= 0 && local.y() < static_cast<Int>(DIM) &&
               local.z() >= 0 && local.z() < static_cast<Int>(DIM);
    }
    
    /// @brief 将世界坐标转换为节点内的线性索引
    /// @param xyz 世界坐标
    /// @return 线性索引 [0, NUM_VALUES)
    Index coordToIndex(const Coord& xyz) const {
        SIMPLE_ASSERT(isInside(xyz));
        const Coord local = xyz - mOrigin;
        return static_cast<Index>(local.z() * DIM * DIM + local.y() * DIM + local.x());
    }
    
    /// @brief 将线性索引转换为节点内的局部坐标
    /// @param index 线性索引
    /// @return 节点内的局部坐标
    Coord indexToLocalCoord(Index index) const {
        SIMPLE_ASSERT(index < NUM_VALUES);
        const Index x = index % DIM;
        const Index y = (index / DIM) % DIM;
        const Index z = index / (DIM * DIM);
        return Coord(static_cast<Int>(x), static_cast<Int>(y), static_cast<Int>(z));
    }
    
    /// @brief 将线性索引转换为世界坐标
    /// @param index 线性索引
    /// @return 世界坐标
    Coord indexToWorldCoord(Index index) const {
        return mOrigin + indexToLocalCoord(index);
    }
    
    /// @}
    
    /// @name 值访问操作
    /// @{
    
    /// @brief 获取指定坐标处的值
    /// @param xyz 世界坐标
    /// @return 体素值
    const ValueType& getValue(const Coord& xyz) const {
        return mValues[coordToIndex(xyz)];
    }
    
    /// @brief 获取指定索引处的值
    /// @param index 线性索引
    /// @return 体素值
    const ValueType& getValue(Index index) const {
        SIMPLE_ASSERT(index < NUM_VALUES);
        return mValues[index];
    }
    
    /// @brief 设置指定坐标处的值
    /// @param xyz 世界坐标
    /// @param value 新值
    void setValue(const Coord& xyz, const ValueType& value) {
        mValues[coordToIndex(xyz)] = value;
    }
    
    /// @brief 设置指定索引处的值
    /// @param index 线性索引
    /// @param value 新值
    void setValue(Index index, const ValueType& value) {
        SIMPLE_ASSERT(index < NUM_VALUES);
        mValues[index] = value;
    }
    
    /// @}
    
    /// @name 活跃状态操作
    /// @{
    
    /// @brief 检查指定坐标的体素是否活跃
    /// @param xyz 世界坐标
    /// @return 活跃状态
    bool isValueOn(const Coord& xyz) const {
        return mActiveMask[coordToIndex(xyz)];
    }
    
    /// @brief 检查指定索引的体素是否活跃
    /// @param index 线性索引  
    /// @return 活跃状态
    bool isValueOn(Index index) const {
        SIMPLE_ASSERT(index < NUM_VALUES);
        return mActiveMask[index];
    }
    
    /// @brief 检查指定坐标的体素是否不活跃
    /// @param xyz 世界坐标
    /// @return 非活跃状态
    bool isValueOff(const Coord& xyz) const {
        return !isValueOn(xyz);
    }
    
    /// @brief 设置指定坐标体素的活跃状态
    /// @param xyz 世界坐标
    /// @param on 活跃状态
    void setActiveState(const Coord& xyz, bool on) {
        mActiveMask[coordToIndex(xyz)] = on;
    }
    
    /// @brief 设置指定索引体素的活跃状态
    /// @param index 线性索引
    /// @param on 活跃状态
    void setActiveState(Index index, bool on) {
        SIMPLE_ASSERT(index < NUM_VALUES);
        mActiveMask[index] = on;
    }
    
    /// @brief 设置体素值并标记为活跃
    /// @param xyz 世界坐标
    /// @param value 新值
    void setValueOn(const Coord& xyz, const ValueType& value) {
        const Index idx = coordToIndex(xyz);
        mValues[idx] = value;
        mActiveMask[idx] = true;
    }
    
    /// @brief 设置体素值并标记为不活跃
    /// @param xyz 世界坐标
    /// @param value 新值
    void setValueOff(const Coord& xyz, const ValueType& value) {
        const Index idx = coordToIndex(xyz);
        mValues[idx] = value;
        mActiveMask[idx] = false;
    }
    
    /// @}
    
    /// @name 批量操作
    /// @{
    
    /// @brief 用指定值填充整个节点
    /// @param fillValue 填充值
    /// @param active 活跃状态
    void fill(const ValueType& fillValue, bool active = true) {
        std::fill(mValues.begin(), mValues.end(), fillValue);
        if (active) {
            mActiveMask.set();
        } else {
            mActiveMask.reset();
        }
    }
    
    /// @brief 清除所有数据，重置为背景值
    /// @param backgroundValue 背景值
    void clear(const ValueType& backgroundValue = zeroVal<ValueType>()) {
        fill(backgroundValue, false);
    }
    
    /// @}
    
    /// @name 内存和性能
    /// @{
    
    /// @brief 计算节点占用的内存字节数
    Index64 memUsage() const {
        return sizeof(*this) + mValues.size() * sizeof(ValueType);
    }
    
    /// @brief 检查两个节点的值是否完全相同
    /// @param other 另一个节点
    /// @param tolerance 比较容差
    bool hasSameValues(const LeafNode& other, const ValueType& tolerance = zeroVal<ValueType>()) const {
        if (mActiveMask != other.mActiveMask) return false;
        
        for (Index i = 0; i < NUM_VALUES; ++i) {
            if (mActiveMask[i]) {  // 只比较活跃的体素
                if (!isApproxEqual(mValues[i], other.mValues[i], tolerance)) {
                    return false;
                }
            }
        }
        return true;
    }
    
    /// @}
    
    /// @name 调试和输出
    /// @{
    
    /// @brief 打印节点信息
    /// @param os 输出流
    /// @param verbose 是否详细输出
    void print(std::ostream& os = std::cout, bool verbose = false) const {
        os << "LeafNode at " << mOrigin 
           << ", active voxels: " << activeVoxelCount() 
           << "/" << NUM_VALUES << std::endl;
           
        if (verbose) {
            os << "Values and states:" << std::endl;
            for (Index i = 0; i < NUM_VALUES; ++i) {
                if (mActiveMask[i]) {
                    const Coord world = indexToWorldCoord(i);
                    os << "  " << world << " = " << mValues[i] << " (active)" << std::endl;
                }
            }
        }
    }
    
    /// @}

    /// @name 迭代器支持 (简化版本)
    /// @{
    
    /// @brief 对所有活跃体素执行操作
    /// @tparam OpT 操作类型
    /// @param op 操作函数对象
    template<typename OpT>
    void forEachActiveVoxel(OpT&& op) const {
        for (Index i = 0; i < NUM_VALUES; ++i) {
            if (mActiveMask[i]) {
                const Coord world = indexToWorldCoord(i);
                op(world, mValues[i]);
            }
        }
    }
    
    /// @brief 对所有活跃体素执行修改操作
    /// @tparam OpT 操作类型
    /// @param op 操作函数对象，签名为 void(const Coord&, ValueType&)
    template<typename OpT>
    void forEachActiveVoxel(OpT&& op) {
        for (Index i = 0; i < NUM_VALUES; ++i) {
            if (mActiveMask[i]) {
                const Coord world = indexToWorldCoord(i);
                op(world, mValues[i]);
            }
        }
    }
    
    /// @}
};

/// @name 类型别名
/// @{

/// 默认的单精度浮点叶子节点
using FloatLeafNode = LeafNode<float>;

/// 整数叶子节点  
using IntLeafNode = LeafNode<int>;

/// 布尔叶子节点 (用于掩码)
using BoolLeafNode = LeafNode<bool>;

/// @}

} // namespace simple_openvdb

#endif // SIMPLE_OPENVDB_LEAFNODE_H
