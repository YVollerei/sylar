#pragma once


#include <memory>

namespace sylar{

template<typename T, typename X = void, int N = 0>
class Singleton{
public:
    static T* GetInstance(){
        static T v;
        return &v; 
    }
};

template<typename T, typename X = void, int N = 0>
class SingletonSptr{
public:
    static std::shared_ptr<T> GetInstance(){
        static std::shared_ptr<T> v = std::make_shared<T>();
        return v;
    }
};


}