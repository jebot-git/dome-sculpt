// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>

namespace dome::detail {
template<class Api,class T>
struct DeviceBuffer {
  Api &api;
  T *data;
  DeviceBuffer(Api &context,std::size_t size):api(context),
      data(size?static_cast<T*>(api.allocate(size*sizeof(T))):nullptr){}
  ~DeviceBuffer(){if(data)api.release(data);}
  DeviceBuffer(const DeviceBuffer &)=delete;
  DeviceBuffer &operator=(const DeviceBuffer &)=delete;
};
} // namespace dome::detail
