#pragma once

#include <memory>
#include <functional>

using std::shared_ptr;
using std::unique_ptr;
using std::function;
using std::bind;

class Buffer;
class TcpConnection;
class Timestamp;

using TcpConnectionPtr=shared_ptr<TcpConnection>;
using ConnectionCallback=function<void(const TcpConnectionPtr&)>;
using CloseCallback=function<void(const TcpConnectionPtr&)>;
using WriteCompleteCallback=function<void(const TcpConnectionPtr&)>;
using MessageCallback=function<void(const TcpConnectionPtr&,Buffer*,Timestamp)>;
using HighWaterMarkCallback=function<void(const TcpConnectionPtr&,size_t)>;