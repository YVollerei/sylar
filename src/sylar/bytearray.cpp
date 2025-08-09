#include "bytearray.h"
#include "log.h"
#include "_endian.h"
#include <cstring>
#include <cmath>
#include <iostream>
#include <iomanip>


static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("system");

namespace sylar{


// 构造指定大小的内存快
ByteArray::Node::Node(size_t s)
    : ptr(new char[s])
    , next(nullptr)
    , size(s){
}

// 无参构造
ByteArray::Node::Node()
    : ptr(nullptr)
    , next(nullptr)
    , size(0){
}

// 析构函数，负责释放内存
ByteArray::Node::~Node(){
    if(ptr){
        delete[] ptr;
    }
}


// 使用指定大小的内存快构造ByteArray(默认4k)
ByteArray::ByteArray(size_t base_size)
    : m_baseSize(base_size)
    , m_position(0)
    , m_capacity(base_size)
    , m_size(0)
    , m_endian(SYLAR_BIG_ENDIAN)
    , m_root(new Node(base_size))
    , m_cur(m_root){
}

// 析构函数
ByteArray::~ByteArray(){
    Node* tmp = m_root;
    while(tmp){
        m_cur = tmp;
        tmp = tmp->next;
        delete m_cur;
    }
}

// 固定长度的写( m_position += sizeof(value) )
// 写入固定长度int8_t类型的数据
void ByteArray::writeFint8(int8_t value){
    write(&value, sizeof(value));
}

// 写入固定长度uint8_t类型的数据
void ByteArray::writeFuint8(uint8_t value){
    write(&value, sizeof(value));
}

// 写入固定长度int16_t类型的数据
void ByteArray::writeFint16(int16_t value){
    // 大于一个字节（8bits）的数据需要先判断字节序
    // 只有固定长度需要考虑字节序
    if(m_endian != SYLAR_BYTE_ORDER){
        value = byteswap(value);
    }
    write(&value, sizeof(value));
}

// 写入固定长度uint16_t类型的数据
void ByteArray::writeFuint16(uint16_t value){
    if(m_endian != SYLAR_BYTE_ORDER){
        value = byteswap(value);
    }
    write(&value, sizeof(value));  
}

// 写入固定长度int32_t类型的数据
void ByteArray::writeFint32(int32_t value){
    if(m_endian != SYLAR_BYTE_ORDER){
        value = byteswap(value);
    }
    write(&value, sizeof(value));
}

// 写入固定长度uint32_t类型的数据
void ByteArray::writeFuint32(uint32_t value){
    if(m_endian != SYLAR_BYTE_ORDER){
        value = byteswap(value);
    }
    write(&value, sizeof(value));
}

// 写入固定长度int64_t类型的数据
void ByteArray::writeFint64(int64_t value){
    if(m_endian != SYLAR_BYTE_ORDER){
        value = byteswap(value);
    }
    write(&value, sizeof(value));
}

// 写入固定长度uint64_t类型的数据
void ByteArray::writeFuint64(uint64_t value){
    if(m_endian != SYLAR_BYTE_ORDER){
        value = byteswap(value);
    }
    write(&value, sizeof(value));
}

// Zigzag压缩算法
static uint32_t EncodeZigzag32(const int32_t& v){
    // Zigzag对于有符号的编码: 编码前先全部转为无符号类型，负数对应一个正奇数，正数（包括 0）对应一个正偶数
    if(v < 0){
        return ((uint32_t)(-v)) * 2 - 1;
    } else {
        return v * 2;
    }
}

static uint64_t EncodeZigzag64(const int64_t& v){
    if(v < 0){
        return ((uint64_t)(-v)) * 2 - 1;
    } else {
        return v * 2;
    }
}

static int32_t DecodeZigzag32(const uint32_t& v){
    // (v & 1): 判断符号位，（正数为-0，负数为-1）
    // (v >> 1): 相当于 v / 2
    return (v >> 1) ^ -(v & 1);
}

static int64_t DecodeZigzag64(const uint64_t& v){
    return (v >> 1) ^ -(v & 1);
}


// 可变长度的写( m_position += 实际占用内存(1 ~ 5) )
// 写入有符号Varint32类型的数据
void ByteArray::writeInt32(int32_t value){
    // 编码为无符号后转为调用无符号版本   
    writeUint32(EncodeZigzag32(value));
}

// 写入有无符号Varint32类型的数据
void ByteArray::writeUint32(uint32_t value){
    uint8_t tmp[5];     // uint32最多5字节
    uint8_t i = 0;      // i记录数据的size（将tmp的size由5压缩到i）
    // 0x7f = 二进制1111111
    while(value > 0x7f){
        // 高位（低7bits以上）还有数据时：
        //  取出当前value的低7位存入tmp，再将value右移7位（移除低7位），继续判断高位

        // (value & 0x7F): 取出低7bits信息
        //  | 0x80: 低位向高位数第8位补一个1
        tmp[i++] = (value & 0x7f) | 0x80;
        // 移除低7位，继续判断高位
        value >>= 7;
    }
    tmp[i++] = value;
    write(tmp, i);
}

// 写入有符号Varint64类型的数据
void ByteArray::writeInt64(int64_t value){
    writeUint64(EncodeZigzag64(value));
}

// 写入有无符号Varint64类型的数据
void ByteArray::writeUint64(uint64_t value){
    uint8_t tmp[10];     // uint64最多10字节
    uint8_t i = 0;      // i记录数据的size（将tmp的size由10压缩到i）
    while(value > 0x7f){
        tmp[i++] = (value & 0x7f) | 0x80;
        value >>= 7;
    }
    tmp[i++] = value;
    write(tmp, i);
}

// 其他类型的写
void ByteArray::writeFloat(float value){
    // float为固定32位，转换为整数处理，double同理
    uint32_t v;
    memcpy(&v, &value, sizeof(value));
    writeFuint32(v);
}

void ByteArray::writeDouble(double value){
    // double固定64位
    uint64_t v;
    memcpy(&v, &value, sizeof(value));
    writeFuint64(v);  
}

// 字符串写
// 字符串长度的类型为固定uint16_t
void ByteArray::writeStringF16(const std::string& value){
    writeFuint16(value.size());
    write(value.c_str(), value.size());
}

// 字符串长度的类型为固定uint32_t
void ByteArray::writeStringF32(const std::string& value){
    writeFuint32(value.size());
    write(value.c_str(), value.size());
}

// 字符串长度的类型为固定uint64_t
void ByteArray::writeStringF64(const std::string& value){
    writeFuint64(value.size());
    write(value.c_str(), value.size());
}

// 字符串长度的类型为可变长（无符号Varint64）
void ByteArray::writeStringVint(const std::string& value){
    // 先对size进行压缩写入
    writeUint64(value.size());
    // 再写入字符串
    write(value.c_str(), value.size());
}

// 写入字符串，无长度
void ByteArray::writeStringWithoutLength(const std::string& value){
    // 不需要写入长度，只写入字符串
    write(value.c_str(), value.size());
}


// 固定长度的读( m_position += sizeof(value) )
// 读取固定长度int8_t类型的数据
int8_t ByteArray::readFint8(){
    int8_t v;
    read(&v, sizeof(v));
    return v;
}

// 读取固定长度uint8_t类型的数据
uint8_t ByteArray::readFuint8(){
    uint8_t v;
    read(&v, sizeof(v));
    return v;
}

// 辅助宏，读取固定长度的整数
//  读取后需要处理字节序问题
#define XX(type) \
    type v; \
    read(&v, sizeof(v)); \
    if(m_endian != SYLAR_BYTE_ORDER){ \
        return byteswap(v); \
    } \
    return v;

// 读取固定长度int16_t类型的数据
int16_t ByteArray::readFint16(){
    XX(int16_t);
}

// 读取固定长度uint16_t类型的数据
uint16_t ByteArray::readFuint16(){
    XX(uint16_t);
}

// 读取固定长度int32_t类型的数据
int32_t ByteArray::readFint32(){
    XX(int32_t);
}

// 读取固定长度uint32_t类型的数据
uint32_t ByteArray::readFuint32(){
    XX(uint32_t);
}

// 读取固定长度int64_t类型的数据
int64_t ByteArray::readFint64(){
    XX(int64_t);
}

// 读取固定长度uint64_t类型的数据
uint64_t ByteArray::readFuint64(){
    XX(uint64_t);
}

# undef XX

// 可变长度的读( m_position += 实际占用内存(1 ~ 5) )
// 读取有符号Varint32类型的数据
int32_t ByteArray::readInt32(){
    // 调用无符号版本后再进行解码还原
    return DecodeZigzag32(readUint32());
}

// 读取有无符号Varint32类型的数据
uint32_t ByteArray::readUint32(){
    uint32_t result = 0;
    for(int i = 0; i < 32; i += 7){
        // 背景：0 至 127（即 7位以内的整数）只需一个字节
        // 每次读8位，第8位为标志位，低7位为数据位（编码时确定）
        //  如果第8位为 0，表示当前读取的是最后一个字节；
        //  如果第8位为 1，表示后续还有字节需要读取

        // 一次读8位（一字节）
        uint8_t b = readFuint8();
        if(b < 0x7f){
            // 没有高位了（第8位为0），表示已经读取完所有有效位，立即退出循环
            result |= ((uint32_t)b) << i;
            break;
        } else {
            // 还有高位，需要先截出低位再左移
            result |= ((uint32_t)(b & 0x7f)) << i;
        }
    }
    return result;
}

// 读取有符号Varint64类型的数据
int64_t ByteArray::readInt64(){
    return DecodeZigzag64(readUint64());
}

// 读取有无符号Varint64类型的数据
uint64_t ByteArray::readUint64(){
    uint64_t result = 0;
    for(int i = 0; i < 64; i += 7){
        uint8_t b = readFuint8();
        if(b < 0x7f){
            result |= ((uint64_t)b) << i;
            break;
        } else {
            result |= ((uint64_t)(b & 0x7f)) << i;
        }
    }
    return result;
}

// 其他类型的写
float ByteArray::readFloat(){
    uint32_t v = readFuint32();
    float value;
    memcpy(&value, &v, sizeof(v));
    return value;
}

double ByteArray::readDouble(){
    uint64_t v = readFuint64();
    double value;
    memcpy(&value, &v, sizeof(v));
    return value;
}

// 字符串写
// 字符串长度的类型为uint16_t
std::string ByteArray::readStringF16(){
    uint16_t len = readFuint16();
    std::string buff;
    buff.resize(len);
    read(&buff[0], len);
    return buff;
}

// 字符串长度的类型为uint32_t
std::string ByteArray::readStringF32(){
    uint32_t len = readFuint32();
    std::string buff;
    buff.resize(len);
    read(&buff[0], len);
    return buff;
}

// 字符串长度的类型为uint64_t
std::string ByteArray::readStringF64(){
    uint64_t len = readFuint64();
    std::string buff;
    buff.resize(len);
    read(&buff[0], len);
    return buff;
}

// 字符串长度的类型为可变长（无符号Varint64）
std::string ByteArray::readStringVint(){
    uint64_t len = readUint64();
    std::string buff;
    buff.resize(len);
    read(&buff[0], len);
    return buff; 
}

// 内部操作
// 清空ByteArray
void ByteArray::clear(){
    // -清空ByteArray，重置数据成员状态
    m_position = 0;    
    // -Node链表中只留一个root
    m_capacity = m_baseSize;
    Node* tmp = m_root->next;
    while(tmp){
        m_cur = tmp;
        tmp = tmp->next;
        delete m_cur;
    }
    m_cur = m_root;
    m_root->next = nullptr;
}

// 辅助函数
// 将buf中size长度的数据写入ByteArray
void ByteArray::write(const void* buf, size_t size){
    if(size == 0){
        return;
    }
    // 将容量增加到足够写完
    addCapacity(size);

    size_t npos = m_position % m_baseSize;      // 写入点在当前Node中的位置
    size_t ncap = m_cur->size - npos;           // 当前Node剩余容量
    size_t bpos = 0;        // buf中的数据写到哪了

    while(size > 0){
        if(ncap >= size){
            // 当前Node能写完
            memcpy(m_cur->ptr + npos, (const char*)buf + bpos, size);
            if(m_cur->size == (npos + size)){
                // 当前Node刚好写满，m_cur指向next
                m_cur = m_cur->next;
            }
            // 更新数据，本次写入了size字节的数据
            m_position += size;
            bpos += size;
            size = 0;
        } else {
            // 当前Node写不完
            memcpy(m_cur->ptr + npos, (const char*)buf + bpos, ncap);
            // 更新数据，本次写入了ncap字节的数据
            m_position += ncap;
            bpos += ncap;
            size -= ncap;
            // 移到下一个Node
            m_cur = m_cur->next;
            ncap = m_cur->size;
            npos = 0;
        }
    }

    // 更新m_size
    if(m_position > m_size){
        m_size = m_position;
    }
}

// 向内存缓存指针buf处读取size长度的数据
void ByteArray::read(void* buf, size_t size){
    // 读取的数据尺寸越界
    if(size > getReadSize()){
        throw std::out_of_range("Read: no enough len");
    }

    // 下面逻辑和write差不多
    size_t npos = m_position % m_baseSize;      // 写入点在当前Node中的位置
    size_t ncap = m_cur->size - npos;           // 当前Node剩余容量
    size_t bpos = 0;        // buf中的数据读到哪了

    while(size > 0){
        if(ncap >= size){
            // 当前Node能读完
            memcpy((char*)buf + bpos, m_cur->ptr + npos, size);
            if(m_cur->size == (npos + size)){
                m_cur = m_cur->next;
            }
            // 更新数据，本次读取了size字节的数据
            m_position += size;
            bpos += size;
            size = 0;
        } else {
            // 当前Node写不完
            memcpy((char*)buf + bpos, m_cur->ptr + npos, ncap);
            // 更新数据，本次读取了ncap字节的数据
            m_position += ncap;
            bpos += ncap;
            size -= ncap;
            // 移到下一个Node
            m_cur = m_cur->next;
            ncap = m_cur->size;
            npos = 0;
        }
    }
}

// 指定读取开始的地方（不改变m_position与m_cur成员变量）
void ByteArray::read(void* buf, size_t size, size_t position) const {
    if(size > (m_size - position)){
        throw std::out_of_range("Read: no enough len");
    }

    size_t npos = position % m_baseSize;      // 写入点在当前Node中的位置
    size_t ncap = m_cur->size - npos;         // 当前Node剩余容量
    size_t bpos = 0;        // buf中的数据读到哪了
    Node* cur = m_cur;

    // SYLAR_LOG_DEBUG(g_logger) << "ByteArray::read buffer: " << std::string(cur->ptr, size);
    while(size > 0){
        if(ncap >= size){
            memcpy((char*)buf + bpos, cur->ptr + npos, size);
            if(cur->size == (npos + size)){
                cur = cur->next;
            }
            position += size;
            bpos += size;
            size = 0;
        } else {
            memcpy((char*)buf + bpos, cur->ptr + npos, ncap);
            position += ncap;
            bpos += ncap;
            size -= ncap;
            cur = cur->next;
            ncap = cur->size;
            npos = 0;
        }
    }
}

// 数据成员相关

// 设置ByteArray当前位置
void ByteArray::setPosition(size_t v){
    if(v > m_capacity){
        throw std::out_of_range("set_position out of range");
    }
    m_position = v;
    // 更新m_size
    if(m_position > m_size){
        m_size = m_position;
    }
    // 更新m_cur位置
    m_cur = m_root;
    while(v > m_cur->size){
        v -= m_cur->size;
        m_cur = m_cur->next;
    }
    if(v == m_cur->size){
        m_cur = m_cur->next;
    }
}

// 返回是否是小端
bool ByteArray::isLittleEndian() const {
    return m_endian == SYLAR_LITTLE_ENDIAN;
}

// 设置是否是小端
void ByteArray::setIsLittleEndian(bool val){
    if(val){
        m_endian = SYLAR_LITTLE_ENDIAN;
    } else {
        m_endian = SYLAR_BIG_ENDIAN;
    }
}

// 文件相关的读写方法
bool ByteArray::writeToFile(const std::string& name) const {
    std::ofstream ofs;
    // 以 截断 + 二进制 方式打开文件流（文件中的旧内容会被清空）
    ofs.open(name, std::ios::trunc | std::ios::binary);
    if(!ofs){
        SYLAR_LOG_ERROR(g_logger) << "writeToFile name=" << name
                << " error, errno=" << errno << " errstr=" << strerror(errno);
        return false;
    }

    // 将可读内容全部写入文件流
    int64_t read_size = getReadSize();
    int64_t pos = m_position;
    Node* cur = m_cur;

    while(read_size > 0){
        // 当前读取位置在Node中的偏移位
        int diff = read_size % m_baseSize;
        // 本次读取的长度
        int64_t len = (read_size > (int64_t)m_baseSize ? m_baseSize : read_size) - diff;
        ofs.write(cur->ptr + diff, len);
        cur = cur->next;
        pos += len;
        read_size -= len;
    }
    return true;
}

// 文件数据读取入ByteArray
bool ByteArray::readFromFile(const std::string& name){
    std::ifstream ifs;
    ifs.open(name, std::ios::binary);
    if(!ifs){
        SYLAR_LOG_ERROR(g_logger) << "readFromFile name=" << name
                << " error, errno=" << errno << " errstr=" << strerror(errno);
        return false;
    }

    // 使用智能指针管理Node链表
    std::shared_ptr<char> buff(new char[m_baseSize], [](char* ptr){ delete[] ptr; });
    while(!ifs.eof()){
        // 一次读取一个Node的数据，读取结果存入buff
        ifs.read(buff.get(), m_baseSize);
        // 将buff中的数据写入ByteArray
        write(buff.get(), ifs.gcount());
    }
    return true;
}

// 其他
// 将ByteArray里面的数据[m_position, m_size)转成std::string
std::string ByteArray::toString() const {
    std::string str;
    str.resize(getReadSize());
    if(str.empty()){
        // 没有可读的数据。返回
        return str;
    }
    read(&str[0], str.size(), m_position);
    return str;
}

// 将ByteArray里面的数据[m_position, m_size)转成16进制的std::string(格式:FF FF FF)
std::string ByteArray::toHexString() const {
    // 获取字符串后再转为16进制
    std::string str = toString();
    std::stringstream ss;

    for(size_t i = 0; i < str.size(); ++i){
        if(i > 0 && i % 32 == 0){
            ss << std::endl;
        }
        // string中的每个字符都转换为16进制输出
        // std::setw(2) << std::setfill('0') << std::hex: 设置每个字符宽度为2字节，使用0填充，转换为16进制输出
        ss << std::setw(2) << std::setfill('0') << std::hex
           << (int)(uint8_t)str[i] << " ";
    }
    return ss.str();
}

// 获取可读取的缓存，保存为iovec数组
uint64_t ByteArray::getReadBuffers(std::vector<iovec>& buffers, uint64_t len, uint64_t position) const {
    len = std::min(len, getReadSize());
    if(len == 0){
        return 0;
    }
    uint64_t size = len;    // 返回值，实际写入的数据size

    size_t npos = position % m_baseSize;
    size_t ncap = m_cur->size - npos;
    struct iovec iov;

    // 定位开始读取的位置
    size_t count = position / m_baseSize;
    Node* cur = m_root;
    while(count > 0){
        cur = cur->next;
        --count;
    }

    // 每个iovec最多存储一个Node的数据
    while(len > 0){
        if(ncap >= len){
            iov.iov_base = cur->ptr + npos;
            iov.iov_len = len;
            len = 0;
        } else {
            iov.iov_base = cur->ptr + npos;
            iov.iov_len = ncap;
            len -= ncap;
            cur = cur->next;
            ncap = cur->size;
            npos = 0;
        }
        buffers.push_back(iov);
    }
    return size;
}

uint64_t ByteArray::getReadBuffers(std::vector<iovec>& buffers, uint64_t len) const {
    len = std::min(len, getReadSize());
    if(len == 0){
        return 0;
    }
    uint64_t size = len;    // 返回值，实际写入的数据size

    size_t npos = m_position % m_baseSize;
    size_t ncap = m_cur->size - npos;
    struct iovec iov;
    Node* cur = m_cur;

    // 每个iovec最多存储一个Node的数据
    while(len > 0){
        if(ncap >= len){
            iov.iov_base = cur->ptr + npos;
            iov.iov_len = len;
            len = 0;
        } else {
            iov.iov_base = cur->ptr + npos;
            iov.iov_len = ncap;
            len -= ncap;
            cur = cur->next;
            ncap = cur->size;
            npos = 0;
        }
        buffers.push_back(iov);
    }
    return size;
}

// 获取可写入的缓存，保存为iovec数组
uint64_t ByteArray::getWriteBuffers(std::vector<iovec>& buffers, uint64_t len){
    if(len == 0){
        return 0;
    }
    SYLAR_ASSERT(m_cur->ptr == m_root->ptr);
    addCapacity(len);
    uint64_t size = len;

    size_t npos = m_position % m_baseSize;
    size_t ncap = m_cur->size - npos;
    struct iovec iov;
    Node* cur = m_cur;
    // SYLAR_LOG_DEBUG(g_logger) << " getWriteBuffers: npos=" << npos 
    //     << " pointer_equal=" << (m_cur->ptr - m_root->ptr); 

    // 每个iovec最多存储一个Node的数据
    while(len > 0){
        if(ncap >= len){
            iov.iov_base = cur->ptr + npos;
            iov.iov_len = len;
            len = 0;
        } else {
            iov.iov_base = cur->ptr + npos;
            iov.iov_len = ncap;
            len -= ncap;
            cur = cur->next;
            ncap = cur->size;
            npos = 0;
        }
        buffers.push_back(iov);
    }
    return size;
}

// 扩容ByteArray
void ByteArray::addCapacity(size_t size){
    if(size == 0){
        return;
    }
    size_t old_cap = getCapacity();
    if(old_cap >= size){
        return;
    }

    size -= old_cap;    // 还需要扩充的部分
    size_t count = ceil(1.0 * size / m_baseSize);   // 需要增加的节点数
    Node* tmp = m_root;
    while(tmp->next){
        // 移到到当前最后一个Node
        tmp = tmp->next;
    }

    Node* first = nullptr;      // first记录扩充的第一个节点
    for(size_t i = 0; i < count; ++i){
        // Node链表尾部新增一个节点
        tmp->next = new Node(m_baseSize);
        if(!first){
            first = tmp->next;
        }
        tmp = tmp->next;
        m_capacity += m_baseSize;
    }

    // 如果容量耗尽，m_cur->next可能指向空，这里更新m_cur
    if(old_cap == 0){
        m_cur = first;
    }
}

}