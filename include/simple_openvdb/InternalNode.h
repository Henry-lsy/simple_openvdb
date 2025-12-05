// Copyright 2023 Simple OpenVDB Contributors
// SPDX-License-Identifier: Apache-2.0

/// @file InternalNode.h  
/// @brief 内部节点 - Simple OpenVDB的中间层节点
///
/// 内部节点是树结构的中间层，它可以包含子节点(更低层的内部节点或叶子节点)
/// 或者瓦片(tiles，表示大块相同值的区域)。这是OpenVDB稀疏性的关键所在。

#ifndef SIMPLE_OPENVDB_INTERNALNODE_H
#define SIMPLE_OPENVDB_INTERNALNODE_H

#include "Types.h"
#include "Coord.h"
#include "LeafNode.h"  // 需要包含叶子节点定义
#include <array>
#include <bitset>
#include <memory>

namespace simple_openvdb {

/// @brief 内部节点类模板
/// @tparam ChildT 子节点类型 (可以是叶子节点或更低层的内部节点)
/// @tparam Log2Dim 节点的Log2维度 (默认4，表示16³=4096个子空间)
///
/// @details
/// 内部节点使用两种方式存储数据：
/// 1. 子节点指针 - 指向实际存在数据的子区域
/// 2. 瓦片值 - 表示整个子区域都是相同值的情况
/// 这种混合存储方式是OpenVDB高效稀疏表示的核心
template<typename ChildT, Index Log2Dim = DEFAULT_INTERNAL_LOG2DIM>
class InternalNode {
public:
    /// @name 类型定义
    /// @{
    
    using ChildNodeType = ChildT;
    using ValueType = typename ChildT::ValueType;
    using Ptr = SharedPtr<InternalNode>;
    
    /// 叶子节点类型 (递归获取)
    using LeafNodeType = typename ChildT::LeafNodeType;
    
    /// @}
    
    /// @name 编译时常量
    /// @{
    
    /// Log2维度
    static constexpr Index LOG2DIM = Log2Dim;
    
    /// 总Log2维度 (当前层级 + 子节点的维度)
    static constexpr Index TOTAL = Log2Dim + ChildT::TOTAL;
    
    /// 一维的子空间数量 (2^Log2Dim)
    static constexpr Index DIM = 1 << Log2Dim;
    
    /// 总子空间数量 (2^(3*Log2Dim))
    static constexpr Index NUM_VALUES = 1 << (3 * Log2Dim);
    
    /// 节点在树中的层级 (叶子节点为0，向上递增)
    static constexpr Index LEVEL = ChildT::LEVEL + 1;
    
    /// @}

private:
    /// @name 内部数据结构
    /// @{
    
    /// @brief 联合体，表示一个子空间可以是子节点或瓦片值
    struct ChildData {
        /// 默认构造为瓦片
        ChildData() : tile(zeroVal<ValueType>()) {}
        
        /// 构造为瓦片
        explicit ChildData(const ValueType& value) : tile(value) {}
        
        /// 构造为子节点
        explicit ChildData(ChildT* child) : child(child) {}
        
        /// 析构函数
        ~ChildData() {
            // 注意：不在这里删除child，由外部管理
        }
        
        union {
            ValueType tile;    ///< 瓦片值
            ChildT* child;     ///< 子节点指针
        };
    };
    
    /// 子空间数据数组，每个元素要么是子节点要么是瓦片值
    std::array<ChildData, NUM_VALUES> mChildData;
    
    /// 子节点掩码 - 标识哪些位置存储的是子节点(1)还是瓦片值(0)
    std::bitset<NUM_VALUES> mChildMask;
    
    /// 活跃状态掩码 - 标识瓦片是否活跃，对子节点无意义
    std::bitset<NUM_VALUES> mActiveMask;
    
    /// 节点在世界空间中的原点坐标
    Coord mOrigin;
    
    /// @}

public:
    /// @name 构造和析构
    /// @{
    
    /// @brief 默认构造函数
    InternalNode() : mOrigin(0, 0, 0) {
        // 初始化所有位置为背景瓦片
        for (Index i = 0; i < NUM_VALUES; ++i) {
            mChildData[i] = ChildData(zeroVal<ValueType>());
        }
        // 所有位置都是瓦片，都不活跃
        mChildMask.reset();
        mActiveMask.reset();
    }
    
    /// @brief 构造函数，指定原点坐标和填充值
    /// @param origin 节点原点坐标
    /// @param fillValue 填充值
    /// @param active 是否将所有瓦片设为活跃
    explicit InternalNode(const Coord& origin,
                         const ValueType& fillValue = zeroVal<ValueType>(),
                         bool active = false)
        : mOrigin(origin.nodeOrigin(LOG2DIM))
    {
        // 初始化所有位置为指定值的瓦片
        for (Index i = 0; i < NUM_VALUES; ++i) {
            mChildData[i] = ChildData(fillValue);
        }
        mChildMask.reset();  // 所有都是瓦片
        if (active) {
            mActiveMask.set();
        } else {
            mActiveMask.reset();
        }
    }
    
    /// @brief 拷贝构造函数
    InternalNode(const InternalNode& other) 
        : mChildMask(other.mChildMask)
        , mActiveMask(other.mActiveMask)
        , mOrigin(other.mOrigin)
    {
        // 深拷贝所有子数据
        for (Index i = 0; i < NUM_VALUES; ++i) {
            if (mChildMask[i]) {
                // 拷贝子节点
                mChildData[i] = ChildData(new ChildT(*other.mChildData[i].child));
            } else {
                // 拷贝瓦片值
                mChildData[i] = ChildData(other.mChildData[i].tile);
            }
        }
    }
    
    /// @brief 析构函数
    ~InternalNode() {
        clear();
    }
    
    /// @brief 赋值操作符
    InternalNode& operator=(const InternalNode& other) {
        if (this != &other) {
            clear();  // 清理当前数据
            
            mChildMask = other.mChildMask;
            mActiveMask = other.mActiveMask;
            mOrigin = other.mOrigin;
            
            // 深拷贝所有子数据
            for (Index i = 0; i < NUM_VALUES; ++i) {
                if (mChildMask[i]) {
                    mChildData[i] = ChildData(new ChildT(*other.mChildData[i].child));
                } else {
                    mChildData[i] = ChildData(other.mChildData[i].tile);
                }
            }
        }
        return *this;
    }
    
    /// @}
    
    /// @name 基本信息查询
    /// @{
    
    /// @brief 获取节点原点坐标
    const Coord& origin() const { return mOrigin; }
    
    /// @brief 获取节点维度
    static constexpr Index dim() { return DIM; }
    
    /// @brief 获取节点层级
    static constexpr Index getLevel() { return LEVEL; }
    
    /// @brief 检查节点是否为空 (没有活跃的瓦片或子节点)
    bool empty() const {
        return mActiveMask.none() && mChildMask.none();
    }
    
    /// @brief 获取子节点数量
    Index childCount() const {
        return static_cast<Index>(mChildMask.count());
    }
    
    /// @brief 获取活跃瓦片数量
    Index activeTileCount() const {
        Index count = 0;
        for (Index i = 0; i < NUM_VALUES; ++i) {
            if (!mChildMask[i] && mActiveMask[i]) {
                ++count;
            }
        }
        return count;
    }
    
    /// @}
    
    /// @name 坐标转换工具
    /// @{
    
    /// @brief 检查世界坐标是否在此节点范围内
    /// @param xyz 世界坐标
    /// @return 如果坐标在节点范围内返回true
    bool isInside(const Coord& xyz) const {
        const Coord local = xyz - mOrigin;
        const Int dim = static_cast<Int>(DIM << ChildT::TOTAL);
        return local.x() >= 0 && local.x() < dim &&
               local.y() >= 0 && local.y() < dim &&
               local.z() >= 0 && local.z() < dim;
    }
    
    /// @brief 将世界坐标转换为子空间索引
    /// @param xyz 世界坐标
    /// @return 子空间的线性索引
    Index coordToIndex(const Coord& xyz) const {
        SIMPLE_ASSERT(isInside(xyz));
        const Coord localOrigin = (xyz - mOrigin).nodeOrigin(ChildT::TOTAL);
        const Coord childCoord = localOrigin >> ChildT::TOTAL;  // 右移得到子空间坐标
        return static_cast<Index>(childCoord.z() * DIM * DIM + childCoord.y() * DIM + childCoord.x());
    }
    
    /// @brief 将子空间索引转换为该子空间的世界原点坐标
    /// @param index 子空间索引
    /// @return 子空间的世界原点坐标
    Coord indexToChildOrigin(Index index) const {
        SIMPLE_ASSERT(index < NUM_VALUES);
        const Index x = index % DIM;
        const Index y = (index / DIM) % DIM;
        const Index z = index / (DIM * DIM);
        const Int childDim = static_cast<Int>(1 << ChildT::TOTAL);
        return mOrigin + Coord(static_cast<Int>(x * childDim), 
                              static_cast<Int>(y * childDim), 
                              static_cast<Int>(z * childDim));
    }
    
    /// @}
    
    /// @name 子节点和瓦片管理
    /// @{
    
    /// @brief 检查指定索引位置是否为子节点
    /// @param index 子空间索引
    /// @return 如果是子节点返回true
    bool isChild(Index index) const {
        SIMPLE_ASSERT(index < NUM_VALUES);
        return mChildMask[index];
    }
    
    /// @brief 检查指定索引位置是否为瓦片
    /// @param index 子空间索引
    /// @return 如果是瓦片返回true
    bool isTile(Index index) const {
        return !isChild(index);
    }
    
    /// @brief 获取子节点指针
    /// @param index 子空间索引
    /// @return 子节点指针，如果不是子节点则返回nullptr
    ChildT* getChild(Index index) const {
        SIMPLE_ASSERT(index < NUM_VALUES);
        return mChildMask[index] ? mChildData[index].child : nullptr;
    }
    
    /// @brief 获取瓦片值
    /// @param index 子空间索引
    /// @return 瓦片值，如果是子节点则行为未定义
    const ValueType& getTileValue(Index index) const {
        SIMPLE_ASSERT(index < NUM_VALUES && !mChildMask[index]);
        return mChildData[index].tile;
    }
    
    /// @brief 设置子节点
    /// @param index 子空间索引
    /// @param child 子节点指针 (节点将接管所有权)
    void setChild(Index index, ChildT* child) {
        SIMPLE_ASSERT(index < NUM_VALUES && child != nullptr);
        
        // 如果原来是子节点，先删除
        if (mChildMask[index]) {
            delete mChildData[index].child;
        }
        
        mChildData[index] = ChildData(child);
        mChildMask[index] = true;
        mActiveMask[index] = false;  // 子节点位置的活跃状态无意义
    }
    
    /// @brief 设置瓦片
    /// @param index 子空间索引
    /// @param value 瓦片值
    /// @param active 是否活跃
    void setTile(Index index, const ValueType& value, bool active) {
        SIMPLE_ASSERT(index < NUM_VALUES);
        
        // 如果原来是子节点，先删除
        if (mChildMask[index]) {
            delete mChildData[index].child;
        }
        
        mChildData[index] = ChildData(value);
        mChildMask[index] = false;
        mActiveMask[index] = active;
    }
    
    /// @}
    
    /// @name 值访问操作
    /// @{
    
    /// @brief 获取指定坐标处的值
    /// @param xyz 世界坐标
    /// @return 体素值
    const ValueType& getValue(const Coord& xyz) const {
        const Index idx = coordToIndex(xyz);
        
        if (mChildMask[idx]) {
            // 递归到子节点
            return mChildData[idx].child->getValue(xyz);
        } else {
            // 返回瓦片值
            return mChildData[idx].tile;
        }
    }
    
    /// @brief 设置指定坐标处的值
    /// @param xyz 世界坐标
    /// @param value 新值
    void setValue(const Coord& xyz, const ValueType& value) {
        const Index idx = coordToIndex(xyz);
        
        if (mChildMask[idx]) {
            // 递归到子节点
            mChildData[idx].child->setValue(xyz, value);
        } else {
            // 如果设置的值和当前瓦片值不同，需要创建子节点
            if (mChildData[idx].tile != value) {
                createChild(idx, xyz, value);
            }
        }
    }
    
    /// @}
    
    /// @name 活跃状态操作
    /// @{
    
    /// @brief 检查指定坐标的值是否活跃
    /// @param xyz 世界坐标
    /// @return 活跃状态
    bool isValueOn(const Coord& xyz) const {
        const Index idx = coordToIndex(xyz);
        
        if (mChildMask[idx]) {
            // 递归到子节点
            return mChildData[idx].child->isValueOn(xyz);
        } else {
            // 返回瓦片的活跃状态
            return mActiveMask[idx];
        }
    }
    
    /// @brief 设置指定坐标的活跃状态
    /// @param xyz 世界坐标
    /// @param on 活跃状态
    void setActiveState(const Coord& xyz, bool on) {
        const Index idx = coordToIndex(xyz);
        
        if (mChildMask[idx]) {
            // 递归到子节点
            mChildData[idx].child->setActiveState(xyz, on);
        } else {
            // 需要创建子节点来支持单个体素的活跃状态设置
            if (mActiveMask[idx] != on) {
                createChild(idx, xyz, mChildData[idx].tile);
                mChildData[idx].child->setActiveState(xyz, on);
            }
        }
    }
    
    /// @}

private:
    /// @name 内部工具函数
    /// @{
    
    /// @brief 在指定位置创建子节点
    /// @param index 子空间索引
    /// @param coordHint 提示坐标，用于确定子节点原点
    /// @param fillValue 子节点的填充值
    void createChild(Index index, const Coord& coordHint, const ValueType& fillValue) {
        SIMPLE_ASSERT(index < NUM_VALUES && !mChildMask[index]);
        
        const Coord childOrigin = indexToChildOrigin(index);
        const bool tileWasActive = mActiveMask[index];
        
        // 创建新的子节点
        ChildT* child = new ChildT(childOrigin, fillValue, tileWasActive);
        
        // 设置为子节点
        mChildData[index] = ChildData(child);
        mChildMask[index] = true;
        mActiveMask[index] = false;  // 子节点位置的活跃状态无意义
    }
    
    /// @}

public:
    /// @name 批量操作
    /// @{
    
    /// @brief 清除所有子节点和瓦片
    void clear() {
        for (Index i = 0; i < NUM_VALUES; ++i) {
            if (mChildMask[i]) {
                delete mChildData[i].child;
                mChildData[i] = ChildData(zeroVal<ValueType>());
            }
        }
        mChildMask.reset();
        mActiveMask.reset();
    }
    
    /// @brief 用指定值填充整个节点
    /// @param fillValue 填充值
    /// @param active 活跃状态
    void fill(const ValueType& fillValue, bool active = true) {
        clear();  // 先清除所有子节点
        
        for (Index i = 0; i < NUM_VALUES; ++i) {
            mChildData[i] = ChildData(fillValue);
        }
        mChildMask.reset();  // 所有都是瓦片
        if (active) {
            mActiveMask.set();
        } else {
            mActiveMask.reset();
        }
    }
    
    /// @}
    
    /// @name 内存和性能
    /// @{
    
    /// @brief 计算节点占用的内存字节数
    Index64 memUsage() const {
        Index64 usage = sizeof(*this);
        
        // 加上所有子节点的内存使用
        for (Index i = 0; i < NUM_VALUES; ++i) {
            if (mChildMask[i]) {
                usage += mChildData[i].child->memUsage();
            }
        }
        
        return usage;
    }
    
    /// @}
    
    /// @name 调试和输出
    /// @{
    
    /// @brief 打印节点信息
    /// @param os 输出流
    /// @param verbose 是否详细输出
    void print(std::ostream& os = std::cout, bool verbose = false) const {
        os << "InternalNode at " << mOrigin 
           << ", level " << LEVEL
           << ", children: " << childCount()
           << ", active tiles: " << activeTileCount() << std::endl;
           
        if (verbose) {
            for (Index i = 0; i < NUM_VALUES; ++i) {
                const Coord childOrigin = indexToChildOrigin(i);
                if (mChildMask[i]) {
                    os << "  Child at " << childOrigin << std::endl;
                } else if (mActiveMask[i]) {
                    os << "  Active tile at " << childOrigin 
                       << " = " << mChildData[i].tile << std::endl;
                }
            }
        }
    }
    
    /// @}
    
    /// @name 迭代器支持 (简化版本)
    /// @{
    
    /// @brief 对所有子节点执行操作
    /// @tparam OpT 操作类型
    /// @param op 操作函数对象，签名为 void(ChildT&)
    template<typename OpT>
    void forEachChild(OpT&& op) {
        for (Index i = 0; i < NUM_VALUES; ++i) {
            if (mChildMask[i]) {
                op(*mChildData[i].child);
            }
        }
    }
    
    /// @brief 对所有活跃瓦片执行操作
    /// @tparam OpT 操作类型  
    /// @param op 操作函数对象，签名为 void(const Coord&, const ValueType&)
    template<typename OpT>
    void forEachActiveTile(OpT&& op) const {
        for (Index i = 0; i < NUM_VALUES; ++i) {
            if (!mChildMask[i] && mActiveMask[i]) {
                const Coord tileOrigin = indexToChildOrigin(i);
                op(tileOrigin, mChildData[i].tile);
            }
        }
    }
    
    /// @}
};

/// @name 类型别名
/// @{

/// 单层内部节点 (内部节点 -> 叶子节点)
template<typename ValueT, Index Log2Dim = DEFAULT_INTERNAL_LOG2DIM>
using InternalNode1 = InternalNode<LeafNode<ValueT>, Log2Dim>;

/// 默认的单精度浮点内部节点
using FloatInternalNode = InternalNode1<float>;

/// 整数内部节点
using IntInternalNode = InternalNode1<int>;

/// @}

} // namespace simple_openvdb

#endif // SIMPLE_OPENVDB_INTERNALNODE_H
