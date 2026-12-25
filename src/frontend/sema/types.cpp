#include "frontend/sema/types.h"

namespace myc {

bool isNumericType(TypeRef::Kind k) {
    return k == TypeRef::Kind::Int || k == TypeRef::Kind::Float;
}

bool isBoolType(TypeRef::Kind k) {
    return k == TypeRef::Kind::Bool;
}

TypeRef::Kind binaryResultType(TokenKind op, TypeRef::Kind lhs, TypeRef::Kind rhs) {
    using K = TypeRef::Kind;
    switch (op) {
        case TokenKind::Plus:
        case TokenKind::Minus:
        case TokenKind::Star:
        case TokenKind::Slash:
        case TokenKind::Percent: {
            if (!isNumericType(lhs) || !isNumericType(rhs)) return K::Unknown;
            if (lhs == K::Float || rhs == K::Float) return K::Float;
            return K::Int;
        }
        case TokenKind::Lt:
        case TokenKind::Le:
        case TokenKind::Gt:
        case TokenKind::Ge: {
            if (!isNumericType(lhs) || !isNumericType(rhs)) return K::Unknown;
            return K::Bool;
        }
        case TokenKind::Eq:
        case TokenKind::Ne: {
            if (lhs == rhs) return K::Bool;
            if (isNumericType(lhs) && isNumericType(rhs)) return K::Bool;
            return K::Unknown;
        }
        case TokenKind::AmpAmp:
        case TokenKind::PipePipe: {
            if (lhs == K::Bool && rhs == K::Bool) return K::Bool;
            return K::Unknown;
        }
        default:
            return K::Unknown;
    }
}

} // namespace myc