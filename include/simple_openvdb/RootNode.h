// Copyright 2023 Simple OpenVDB Contributors
// SPDX-License-Identifier: Apache-2.0

/// @file RootNode.h
/// @brief 根节点 - Simple OpenVDB的顶层节点
///
/// 根节点是树结构的顶层，使用哈希表来存储稀疏的子空间。
/// 与内部节点和叶子节点不同，根节点没有固定的大小限制，可以动态扩展。

#ifndef SIMPLE_OPENVDB_ROOTNODE_H
#define SIMPLE_OPENVDB_ROOTNODE_H

#include "Types.h"
#include "Coord.h"
#include "InternalNode.h"  // 需要包含内部节点定义
#include <unordered_map>
#include <iostream>

namespace simple_openvdb {

/// @brief 根节点类模板
/// @tparam ChildT 子节点类型 (通常是内部节点)
///
/// @details
/// 根节点使用哈希表来管理稀疏的3D空间，每个条目要么是子节点要么是瓦片。
/// 这种设计允许OpenVDB处理几乎无限大的3D空间，而只为实际包含数据的区域分配内存。
template<typename ChildT>
class RootNode {
public:
    /// @name 类型定义
    /// @{
    
    using ChildNodeType = ChildT;
    using ValueType = typename ChildT::ValueType;
    using Ptr = SharedPtr<RootNode>;
    
    /// @}
    
    /// @name 编译时常量
    /// @{
    
    /// 总Log2维度 (子节点的总维度)
    static constexpr Index TOTAL = ChildT::TOTAL;
    
    /// 节点在树中的层级 (最高层)
    static constexpr Index LEVEL = ChildT::LEVEL + 1;
    
    /// @}

private:
    /// @name 内部数据结构
    /// @{
    
    /// @brief 瓦片结构，表示大块相同值的区域
    struct Tile {
        ValueType value;  ///< 瓦片值
        bool active;      ///< 活跃状态
        
        /// 默认构造函数
        Tile() : value(zeroVal<ValueType>()), active(false) {}
        
        /// 构造函数
        Tile(const ValueType& v, bool a) : value(v), active(a) {}
    };
    
    /// @brief 节点条目，要么是子节点要么是瓦片
    struct NodeEntry {
        ChildT* child;  ///< 子节点指针，如果为nullptr则表示瓦片
        Tile tile;      ///< 瓦片数据
        
        /// 默认构造为瓦片
        NodeEntry() : child(nullptr) {}
        
        /// 构造为瓦片
        explicit NodeEntry(const ValueType& value, bool active = false) 
            : child(nullptr), tile(value, active) {}
        
        /// 构造为子节点
        explicit NodeEntry(ChildT* childPtr) : child(childPtr) {}
        
        /// 析构函数
        ~NodeEntry() {
            // 注意：不在这里删除child，由外部管理
        }
        
        /// 检查是否为子节点
        bool isChild() const { return child != nullptr; }
        
        /// 检查是否为瓦片
        bool isTile() const { return child == nullptr; }
        
        /// 检查是否为活跃瓦片
        bool isActiveTile() const { return isTile() && tile.active; }
        
        /// 检查是否为非活跃瓦片
        bool isInactiveTile() const { return isTile() && !tile.active; }
    };
    
    /// 使用哈希表存储节点条目，键为子空间的原点坐标
    using NodeTable = std::unordered_map<Coord, NodeEntry, CoordHash>;
    
    /// 节点表
    NodeTable mTable;
    
    /// 背景值 - 未显式存储区域的默认值
    ValueType mBackground;
    
    /// @}

public:
    /// @name 构造和析构
    /// @{
    
    /// @brief 默认构造函数
    RootNode() : mBackground(zeroVal<ValueType>()) {}
    
    /// @brief 构造函数，指定背景值
    /// @param backgroundValue 背景值
    explicit RootNode(const ValueType& backgroundValue) 
        : mBackground(backgroundValue) {}
    
    /// @brief 拷贝构造函数
    RootNode(const RootNode& other) : mBackground(other.mBackground) {
        // 深拷贝所有条目
        for (const auto& [coord, entry] : other.mTable) {
            if (entry.isChild()) {
                mTable[coord] = NodeEntry(new ChildT(*entry.child));
            } else {
                mTable[coord] = NodeEntry(entry.tile.value, entry.tile.active);
            }
        }
    }
    
    /// @brief 析构函数
    ~RootNode() {
        clear();
    }
    
    /// @brief 赋值操作符
    RootNode& operator=(const RootNode& other) {
        if (this != &other) {
            clear();  // 清理当前数据
            
            mBackground = other.mBackground;
            
            // 深拷贝所有条目
            for (const auto& [coord, entry] : other.mTable) {
                if (entry.isChild()) {
                    mTable[coord] = NodeEntry(new ChildT(*entry.child));
                } else {
                    mTable[coord] = NodeEntry(entry.tile.value, entry.tile.active);
                }
            }
        }
        return *this;
    }
    
    /// @}
    
    /// @name 基本信息查询
    /// @{
    
    /// @brief 获取背景值
    const ValueType& background() const { return mBackground; }
    
    /// @brief 设置背景值
    void setBackground(const ValueType& value) { mBackground = value; }
    
    /// @brief 获取节点层级
    static constexpr Index getLevel() { return LEVEL; }
    
    /// @brief 检查根节点是否为空
    bool empty() const { return mTable.empty(); }
    
    /// @brief 获取子节点数量
    Index childCount() const {
        Index count = 0;
        for (const auto& [coord, entry] : mTable) {
            if (entry.isChild()) ++count;
        }
        return count;
    }
    
    /// @brief 获取瓦片数量
    Index tileCount() const {
        return static_cast<Index>(mTable.size()) - childCount();
    }
    
    /// @brief 获取活跃瓦片数量
    Index activeTileCount() const {
        Index count = 0;
        for (const auto& [coord, entry] : mTable) {
            if (entry.isActiveTile()) ++count;
        }
        return count;
    }
    
    /// @}
    
    /// @name 坐标转换工具
    /// @{
    
    /// @brief 将世界坐标转换为子空间的键坐标
    /// @param xyz 世界坐标
    /// @return 子空间的原点坐标，用作哈希表的键
    Coord coordToKey(const Coord& xyz) const {
        return xyz.nodeOrigin(TOTAL);
    }
    
    /// @}
    
    /// @name 条目管理
    /// @{
    
    /// @brief 查找指定坐标对应的条目
    /// @param xyz 世界坐标
    /// @return 条目的迭代器，如果不存在则返回end()
    typename NodeTable::iterator findEntry(const Coord& xyz) {
        return mTable.find(coordToKey(xyz));
    }
    
    /// @brief 查找指定坐标对应的条目 (const版本)
    /// @param xyz 世界坐标
    /// @return 条目的迭代器，如果不存在则返回end()
    typename NodeTable::const_iterator findEntry(const Coord& xyz) const {
        return mTable.find(coordToKey(xyz));
    }
    
    /// @brief 设置子节点
    /// @param key 子空间的键坐标
    /// @param child 子节点指针 (节点将接管所有权)
    void setChild(const Coord& key, ChildT* child) {
        SIMPLE_ASSERT(child != nullptr);
        
        auto it = mTable.find(key);
        if (it != mTable.end()) {
            // 如果原来是子节点，先删除
            if (it->second.isChild()) {
                delete it->second.child;
            }
            it->second = NodeEntry(child);
        } else {
            mTable[key] = NodeEntry(child);
        }
    }
    
    /// @brief 设置瓦片
    /// @param key 子空间的键坐标
    /// @param value 瓦片值
    /// @param active 是否活跃
    void setTile(const Coord& key, const ValueType& value, bool active) {
        auto it = mTable.find(key);
        if (it != mTable.end()) {
            // 如果原来是子节点，先删除
            if (it->second.isChild()) {
                delete it->second.child;
            }
            it->second = NodeEntry(value, active);
        } else {
            mTable[key] = NodeEntry(value, active);
        }
    }
    
    /// @brief 移除指定的条目
    /// @param key 子空间的键坐标
    void removeEntry(const Coord& key) {
        auto it = mTable.find(key);
        if (it != mTable.end()) {
            if (it->second.isChild()) {
                delete it->second.child;
            }
            mTable.erase(it);
        }
    }
    
    /// @}
    
    /// @name 值访问操作
    /// @{
    
    /// @brief 获取指定坐标处的值
    /// @param xyz 世界坐标
    /// @return 体素值
    const ValueType& getValue(const Coord& xyz) const {
        auto it = findEntry(xyz);
        
        if (it != mTable.end()) {
            const NodeEntry& entry = it->second;
            if (entry.isChild()) {
                // 递归到子节点
                return entry.child->getValue(xyz);
            } else {
                // 返回瓦片值
                return entry.tile.value;
            }
        } else {
            // 返回背景值
            return mBackground;
        }
    }
    
    /// @brief 设置指定坐标处的值
    /// @param xyz 世界坐标
    /// @param value 新值
    void setValue(const Coord& xyz, const ValueType& value) {
        const Coord key = coordToKey(xyz);
        auto it = mTable.find(key);
        
        if (it != mTable.end()) {
            NodeEntry& entry = it->second;
            if (entry.isChild()) {
                // 递归到子节点
                entry.child->setValue(xyz, value);
            } else {
                // 如果设置的值和当前瓦片值不同，需要创建子节点
                if (entry.tile.value != value) {
                    createChild(key, xyz, value);
                }
            }
        } else {
            // 如果值和背景值不同，需要创建条目
            if (value != mBackground) {
                createChild(key, xyz, value);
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
        auto it = findEntry(xyz);
        
        if (it != mTable.end()) {
            const NodeEntry& entry = it->second;
            if (entry.isChild()) {
                // 递归到子节点
                return entry.child->isValueOn(xyz);
            } else {
                // 返回瓦片的活跃状态
                return entry.tile.active;
            }
        } else {
            // 背景值默认不活跃
            return false;
        }
    }
    
    /// @brief 设置指定坐标的活跃状态
    /// @param xyz 世界坐标
    /// @param on 活跃状态
    void setActiveState(const Coord& xyz, bool on) {
        const Coord key = coordToKey(xyz);
        auto it = mTable.find(key);
        
        if (it != mTable.end()) {
            NodeEntry& entry = it->second;
            if (entry.isChild()) {
                // 递归到子节点
                entry.child->setActiveState(xyz, on);
            } else {
                // 需要创建子节点来支持单个体素的活跃状态设置
                if (entry.tile.active != on) {
                    createChild(key, xyz, entry.tile.value);
                    mTable[key].child->setActiveState(xyz, on);
                }
            }
        } else {
            // 如果要设置为活跃，需要创建条目
            if (on) {
                createChild(key, xyz, mBackground);
                mTable[key].child->setActiveState(xyz, on);
            }
        }
    }
    
    /// @brief 设置值并标记为活跃
    /// @param xyz 世界坐标
    /// @param value 新值
    void setValueOn(const Coord& xyz, const ValueType& value) {
        setValue(xyz, value);
        setActiveState(xyz, true);
    }
    
    /// @brief 设置值并标记为不活跃
    /// @param xyz 世界坐标
    /// @param value 新值
    void setValueOff(const Coord& xyz, const ValueType& value) {
        setValue(xyz, value);
        setActiveState(xyz, false);
    }
    
    /// @}

private:
    /// @name 内部工具函数
    /// @{
    
    /// @brief 在指定位置创建子节点
    /// @param key 子空间的键坐标
    /// @param coordHint 提示坐标，用于确定需要设置的值
    /// @param hintValue 需要设置的值
    void createChild(const Coord& key, const Coord& coordHint, const ValueType& hintValue) {
        auto it = mTable.find(key);
        ValueType fillValue = mBackground;
        bool tileWasActive = false;
        
        if (it != mTable.end() && it->second.isTile()) {
            fillValue = it->second.tile.value;
            tileWasActive = it->second.tile.active;
        }
        
        // 创建新的子节点
        ChildT* child = new ChildT(key, fillValue, tileWasActive);
        
        // 设置提示坐标的值
        if (hintValue != fillValue || !tileWasActive) {
            child->setValue(coordHint, hintValue);
        }
        
        // 更新或插入条目
        mTable[key] = NodeEntry(child);
    }
    
    /// @}

public:
    /// @name 批量操作
    /// @{
    
    /// @brief 清除所有子节点和瓦片
    void clear() {
        for (auto& [coord, entry] : mTable) {
            if (entry.isChild()) {
                delete entry.child;
            }
        }
        mTable.clear();
    }
    
    /// @brief 添加叶子节点到树中
    /// @param leaf 叶子节点指针
    /// @details 这个方法会根据需要创建中间层的内部节点
    void addLeaf(typename ChildT::LeafNodeType* leaf) {
        if (!leaf) return;
        
        const Coord& leafOrigin = leaf->origin();
        const Coord key = coordToKey(leafOrigin);
        
        auto it = mTable.find(key);
        if (it != mTable.end() && it->second.isChild()) {
            // 如果已经有子节点，递归添加
            if constexpr (ChildT::LEVEL > 1) {
                // 多层情况：递归到内部节点
                it->second.child->addLeaf(leaf);
            } else {
                // 单层情况：直接替换叶子节点
                delete it->second.child;
                it->second = NodeEntry(static_cast<ChildT*>(leaf));
            }
        } else {
            // 创建新的子节点路径
            if constexpr (ChildT::LEVEL > 1) {
                // 多层情况：创建内部节点
                ChildT* child = new ChildT(key, mBackground, false);
                child->addLeaf(leaf);
                setChild(key, child);
            } else {
                // 单层情况：直接设置叶子节点
                setChild(key, static_cast<ChildT*>(leaf));
            }
        }
    }
    
    /// @}
    
    /// @name 内存和性能
    /// @{
    
    /// @brief 计算节点占用的内存字节数
    Index64 memUsage() const {
        Index64 usage = sizeof(*this) + mTable.bucket_count() * sizeof(typename NodeTable::value_type);
        
        // 加上所有子节点的内存使用
        for (const auto& [coord, entry] : mTable) {
            if (entry.isChild()) {
                usage += entry.child->memUsage();
            }
        }
        
        return usage;
    }
    
    /// @brief 获取表的大小
    Index getTableSize() const {
        return static_cast<Index>(mTable.size());
    }
    
    /// @}
    
    /// @name 调试和输出
    /// @{
    
    /// @brief 打印节点信息
    /// @param os 输出流
    /// @param verbose 是否详细输出
    void print(std::ostream& os = std::cout, bool verbose = false) const {
        os << "RootNode with " << mTable.size() << " entries" << std::endl;
        os << "  Background: " << mBackground << std::endl;
        os << "  Children: " << childCount() << std::endl;
        os << "  Active tiles: " << activeTileCount() << std::endl;
        os << "  Inactive tiles: " << (tileCount() - activeTileCount()) << std::endl;
        
        if (verbose) {
            for (const auto& [coord, entry] : mTable) {
                if (entry.isChild()) {
                    os << "  Child at " << coord << std::endl;
                } else {
                    os << "  Tile at " << coord 
                       << " = " << entry.tile.value 
                       << (entry.tile.active ? " (active)" : " (inactive)") << std::endl;
                }
            }
        }
    }
    
    /// @}
    
    /// @name 迭代器支持 (简化版本)
    /// @{
    
    /// @brief 对所有子节点执行操作
    /// @tparam OpT 操作类型
    /// @param op 操作函数对象，签名为 void(const Coord&, ChildT&)
    template<typename OpT>
    void forEachChild(OpT&& op) {
        for (auto& [coord, entry] : mTable) {
            if (entry.isChild()) {
                op(coord, *entry.child);
            }
        }
    }
    
    /// @brief 对所有活跃瓦片执行操作
    /// @tparam OpT 操作类型
    /// @param op 操作函数对象，签名为 void(const Coord&, const ValueType&)
    template<typename OpT>
    void forEachActiveTile(OpT&& op) const {
        for (const auto& [coord, entry] : mTable) {
            if (entry.isActiveTile()) {
                op(coord, entry.tile.value);
            }
        }
    }
    
    /// @brief 对所有条目执行操作
    /// @tparam OpT 操作类型
    /// @param op 操作函数对象，签名为 void(const Coord&, const NodeEntry&)
    template<typename OpT>
    void forEachEntry(OpT&& op) const {
        for (const auto& [coord, entry] : mTable) {
            op(coord, entry);
        }
    }
    
    /// @}
};

/// @name 类型别名
/// @{

/// 前向声明
template<typename ValueT, Index Log2Dim> class LeafNode;
template<typename ChildT, Index Log2Dim> class InternalNode;

/// 3层树的根节点 (Root -> Internal -> Leaf)
template<typename ValueT, Index InternalLog2Dim = DEFAULT_INTERNAL_LOG2DIM>
using RootNode3 = RootNode<InternalNode<LeafNode<ValueT>, InternalLog2Dim>>;

/// 默认的单精度浮点根节点
using FloatRootNode = RootNode3<float>;

/// 整数根节点
using IntRootNode = RootNode3<int>;

/// @}

} // namespace simple_openvdb

#endif // SIMPLE_OPENVDB_ROOTNODE_H
