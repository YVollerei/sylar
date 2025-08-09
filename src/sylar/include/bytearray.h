#pragma once


#include <memory>
#include <vector>
#include <string>
#include <sys/types.h>
#include <sys/socket.h>


namespace sylar{

class ByteArray{
public:
    using ptr = std::shared_ptr<ByteArray>;

    // ByteArray的存储节点(内存块)
    struct Node{
        // 构造指定大小的内存快
        Node(size_t s);

        // 无参构造
        Node();

        // 析构函数，负责释放内存
        ~Node();

        // 内存块地址
        char* ptr;
        // 下一个内存块地址
        Node* next;
        // 内存块大小
        size_t size;
    };

    // 使用指定大小的内存快构造ByteArray(默认4k)
    ByteArray(size_t base_size = 4096);

    // 析构函数
    ~ByteArray();

// 固定长度的写( m_position += sizeof(value) )
    // 写入固定长度int8_t类型的数据
    void writeFint8(int8_t value);

    // 写入固定长度uint8_t类型的数据
    void writeFuint8(uint8_t value);

    // 写入固定长度int16_t类型的数据
    void writeFint16(int16_t value);

    // 写入固定长度uint16_t类型的数据
    void writeFuint16(uint16_t value);

    // 写入固定长度int32_t类型的数据
    void writeFint32(int32_t value);

    // 写入固定长度uint32_t类型的数据
    void writeFuint32(uint32_t value);

    // 写入固定长度int64_t类型的数据
    void writeFint64(int64_t value);

    // 写入固定长度uint64_t类型的数据
    void writeFuint64(uint64_t value);

// 可变长度的写( m_position += 实际占用内存(1 ~ 5) )
    // varint: 可变长度（MySQL中好像见过）
    // 对一个字节（8位）和两个字节（16位）的压缩意义不大，所以只保留varint32和varint64

    // 写入有符号Varint32类型的数据
    void writeInt32(int32_t value);

    // 写入有无符号Varint32类型的数据
    void writeUint32(uint32_t value);

    // 写入有符号Varint64类型的数据
    void writeInt64(int64_t value);

    // 写入有无符号Varint64类型的数据
    void writeUint64(uint64_t value);

// 其他类型的写
    void writeFloat(float value);

    void writeDouble(double value);

// 字符串写
    // 字符串长度的类型为uint16_t
    void writeStringF16(const std::string& value);

    // 字符串长度的类型为uint32_t
    void writeStringF32(const std::string& value);

    // 字符串长度的类型为uint64_t
    void writeStringF64(const std::string& value);

    // 字符串长度的类型为可变长（无符号Varint64）
    void writeStringVint(const std::string& value);

    // 写入字符串，无长度
    void writeStringWithoutLength(const std::string& value);


// 固定长度的读( m_position += sizeof(value) )
    // 读取固定长度int8_t类型的数据
    int8_t readFint8();

    // 读取固定长度uint8_t类型的数据
    uint8_t readFuint8();

    // 读取固定长度int16_t类型的数据
    int16_t readFint16();

    // 读取固定长度uint16_t类型的数据
    uint16_t readFuint16();

    // 读取固定长度int32_t类型的数据
    int32_t readFint32();

    // 读取固定长度uint32_t类型的数据
    uint32_t readFuint32();

    // 读取固定长度int64_t类型的数据
    int64_t readFint64();

    // 读取固定长度uint64_t类型的数据
    uint64_t readFuint64();

// 可变长度的读( m_position += 实际占用内存 )
    // 对一个字节（8位）和两个字节（16位）的压缩意义不大，所以只保留varint32和varint64

    // 读取有符号Varint32类型的数据
    int32_t readInt32();

    // 读取有无符号Varint32类型的数据
    uint32_t readUint32();

    // 读取有符号Varint64类型的数据
    int64_t readInt64();

    // 读取有无符号Varint64类型的数据
    uint64_t readUint64();

// 其他类型的写
    float readFloat();

    double readDouble();

// 字符串写
    // 字符串长度的类型为uint16_t
    std::string readStringF16();

    // 字符串长度的类型为uint32_t
    std::string readStringF32();

    // 字符串长度的类型为uint64_t
    std::string readStringF64();

    // 字符串长度的类型为可变长（无符号Varint64）
    std::string readStringVint();

// 内部操作
    // 清空ByteArray
    void clear();

// 辅助函数
    // 将buf中size长度的数据写入ByteArray
    void write(const void* buf, size_t size);

    // 向内存缓存指针buf处读取size长度的数据
    void read(void* buf, size_t size);

    // 指定读取开始的地方（不改变m_position与m_cur成员变量）
    void read(void* buf, size_t size, size_t position) const;

// 数据成员相关
    // 返回ByteArray当前位置
    size_t getPosition() const { return m_position; }
    // 设置ByteArray当前位置
    void setPosition(size_t v);

    // 返回内存块大小
    size_t getBaseSize() const { return m_baseSize; }

    // 返回可读取数据的大小
    size_t getReadSize() const { return m_size - m_position; }

    // 返回是否是小端
    bool isLittleEndian() const;

    // 设置是否是小端
    void setIsLittleEndian(bool val);

    // 返回数据长度
    size_t getSize() const { return m_size; }

// 文件相关的读写方法
    // ByteArray数据写入文件
    //  name: 文件名
    bool writeToFile(const std::string& name) const;

    // 文件数据读取入ByteArray
    bool readFromFile(const std::string& name);

// 其他
    // 将ByteArray里面的数据[m_position, m_size)转成std::string
    std::string toString() const;

    // 将ByteArray里面的数据[m_position, m_size)转成16进制的std::string(格式:FF FF FF)
    std::string toHexString() const;

    // 获取可读取的缓存，保存为iovec数组，返回实际数据长度
    // · buffers: 保存可读取数据的iovec数组
    // · len: 读取数据的长度
    // · position: 读取数据的位置
    uint64_t getReadBuffers(std::vector<iovec>& buffers, uint64_t len, uint64_t position) const;
    uint64_t getReadBuffers(std::vector<iovec>& buffers, uint64_t len = ~0ull) const;
    
    // 获取可写入的缓存，保存为iovec数组
    uint64_t getWriteBuffers(std::vector<iovec>& buffers, uint64_t len);

    char* getRoot() const { return m_root->ptr; }
private:
// 内存相关操作
    // 扩容ByteArray
    void addCapacity(size_t size);

    // 获取当前可写入容量
    size_t getCapacity() const { return m_capacity - m_position; }

private:
    // 内存块的大小（Node结构体容量的大小）
    size_t m_baseSize;
    // 当前操作位置
    size_t m_position;
    // 当前总容量
    size_t m_capacity;
    // 当前数据大小
    size_t m_size;
    // 字节序，默认为大端
    int8_t m_endian;
    // 第一个内存块
    Node* m_root;
    // 当前操作的内存快
    Node* m_cur;
};

}