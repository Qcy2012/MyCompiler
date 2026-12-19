#pragma once

#include <string>

namespace myc {

// 用内嵌的 LLD COFF 链接器把 obj 链接成 exe。
// 返回 true 表示成功。
bool linkToExecutable(const std::string& objPath,
                      const std::string& exePath);

} // namespace myc