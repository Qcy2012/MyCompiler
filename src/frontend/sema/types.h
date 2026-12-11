#pragma once

#include "frontend/parser/ast.h"

namespace myc {

// 把语法层的 TypeRef 规范化成语义层可用的类型
// 目前 TypeRef 已经够用，这个函数主要做合法性校验
bool isNumericType(TypeRef::Kind k);
bool isBoolType(TypeRef::Kind k);

// 二元算术/比较运算的结果类型推导
// 返回 Unknown 表示类型不合法
TypeRef::Kind binaryResultType(TokenKind op, TypeRef::Kind lhs, TypeRef::Kind rhs);

} // namespace myc