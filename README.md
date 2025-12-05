# Simple OpenVDB - 渐进式学习项目

这是一个简化的OpenVDB实现，旨在帮助理解OpenVDB的核心架构和设计模式。

## 项目目标

通过模仿OpenVDB的核心设计，创建一个从简单到复杂的渐进式学习项目：

1. **理解稀疏数据结构** - 学习分层树状结构如何表示3D稀疏数据
2. **掌握模板元编程** - 学习如何使用C++模板实现灵活的类型系统
3. **学习高效内存管理** - 理解缓存友好和内存紧凑的数据结构
4. **体验工业级设计模式** - 学习访问器、迭代器、策略模式等

## 学习路径

### 第一阶段：基础架构 (Phase 1)
- [x] 基础类型定义 (`Types.h`)
- [x] 坐标系统 (`Coord.h`) 
- [x] 叶子节点 (`LeafNode.h`)
- [x] 根节点 (`RootNode.h`)
- [x] 内部节点 (`InternalNode.h`)
- [x] 树结构 (`Tree.h`)

### 第二阶段：访问优化 (Phase 2)
- [ ] 值访问器 (`ValueAccessor.h`)
- [ ] 迭代器系统 (`Iterator.h`)
- [ ] 活跃状态管理

### 第三阶段：高级特性 (Phase 3)
- [ ] 模板元编程工具
- [ ] 多级树配置
- [ ] 并行处理支持

## 目录结构

```
simple_openvdb/
├── include/simple_openvdb/    # 头文件
│   ├── Types.h               # 基础类型定义
│   ├── Coord.h               # 坐标系统
│   ├── LeafNode.h            # 叶子节点
│   ├── RootNode.h            # 根节点
│   ├── InternalNode.h        # 内部节点
│   ├── Tree.h                # 树结构
│   └── ...
├── src/                      # 源文件实现
├── examples/                 # 示例程序
│   ├── basic_usage.cpp       # 基本使用示例
│   ├── tree_construction.cpp # 树构建示例
│   └── ...
├── tests/                    # 单元测试
└── README.md                 # 本文件
```

## 编译和使用

```bash
# 编译示例
cd examples
g++ -std=c++14 -I../include basic_usage.cpp -o basic_usage

# 运行示例
./basic_usage
```

## 与OpenVDB的对比

| 特性 | OpenVDB | Simple OpenVDB |
|------|---------|-----------------|
| 树深度 | 4级树 (Root->Internal->Internal->Leaf) | 3级树 (Root->Internal->Leaf) |
| 默认配置 | Log2Dim=(5,4,3) | Log2Dim=(4,3) |
| 值类型 | 支持所有数值类型 | 主要支持float/int |
| 并行处理 | TBB | 串行实现 |
| 内存优化 | 高度优化 | 简化但清晰 |

## 核心概念说明

### 1. 分层稀疏表示
- **Voxel**: 体素，3D网格中的基本单元
- **Tile**: 瓦片，表示大块相同值的区域
- **Node**: 节点，树结构的基本组成单元

### 2. 树结构层次
```
RootNode (动态大小哈希表)
    ↓
InternalNode (固定大小数组, 16³)
    ↓  
LeafNode (固定大小数组, 8³)
    ↓
Voxel (实际数据值)
```

### 3. 坐标系统
- 使用3D整数坐标 (x, y, z)
- 通过位操作快速定位到对应节点
- 支持负坐标和大范围坐标

## 学习重点

1. **理解稀疏性**: 为什么需要稀疏数据结构？
2. **掌握位操作**: 坐标如何映射到树结构？
3. **学习模板技巧**: 如何实现类型安全的通用代码？
4. **体验内存优化**: 如何设计缓存友好的数据结构？

通过这个项目，你将深入理解现代C++在大规模3D数据处理中的应用！
