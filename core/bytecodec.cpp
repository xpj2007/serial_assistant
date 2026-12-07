#include "bytecodec.h"

namespace {

/*============================小端字节拷贝===============================*/
// 把 frame 中 offset 起的 count 个字节按原顺序拷出；越界时清零并返回 false
bool copyLittleEndian(const QByteArray &frame, int offset, int count, quint8 *out)
{
    if (count <= 0 || offset < 0 || frame.size() < offset + count) {
        for (int i = 0; i < count; ++i) {
            out[i] = 0;
        }
        return false;
    }
    for (int i = 0; i < count; ++i) {
        out[i] = static_cast<quint8>(frame.at(offset + i));
    }
    return true;
}

} // namespace

namespace ByteCodec {

/*============================下拉框文本 → 枚举==========================*/
TextFormat textFormatFromText(const QString &text)
{
    if (text == QLatin1String("HEX"))   return TextFormat::Hex;
    if (text == QLatin1String("UTF-8")) return TextFormat::Utf8;
    if (text == QLatin1String("GBK"))   return TextFormat::Gbk;
    return TextFormat::Ascii;
}

ValueType valueTypeFromText(const QString &text)
{
    if (text == QLatin1String("uint16_t")) return ValueType::Uint16;
    if (text == QLatin1String("uint32_t")) return ValueType::Uint32;
    if (text == QLatin1String("int"))      return ValueType::Int32;
    if (text == QLatin1String("float"))    return ValueType::Float;
    if (text == QLatin1String("double"))   return ValueType::Double;
    return ValueType::Uint8;
}

/*============================字节 ↔ 文本===============================*/
QString formatHex(const QByteArray &data)
{
    return QString::fromLatin1(data.toHex(' ').toUpper());
}

QByteArray encodeText(const QString &text, TextFormat format)
{
    switch (format) {
    case TextFormat::Hex: {
        QString hex = text;
        hex.remove(QLatin1Char(' '));
        return QByteArray::fromHex(hex.toUtf8());
    }
    case TextFormat::Utf8:
        return text.toUtf8();
    case TextFormat::Gbk:
        return text.toLocal8Bit();
    case TextFormat::Ascii:
    default:
        return text.toLatin1();
    }
}

QString decodeBytes(const QByteArray &data, TextFormat format)
{
    switch (format) {
    case TextFormat::Hex:
        return formatHex(data);
    case TextFormat::Utf8:
        return QString::fromUtf8(data);
    case TextFormat::Gbk:
        return QString::fromLocal8Bit(data);
    case TextFormat::Ascii:
    default:
        return QString::fromLatin1(data);
    }
}

/*============================小端数值还原===============================*/
quint8 toUint8(const QByteArray &frame, int offset)
{
    return static_cast<quint8>(frame.at(offset));
}

quint16 toUint16(const QByteArray &frame, int offset)
{
    union { quint16 value; quint8 bytes[2]; } conv;
    copyLittleEndian(frame, offset, static_cast<int>(sizeof(conv.bytes)), conv.bytes);
    return conv.value;
}

quint32 toUint32(const QByteArray &frame, int offset)
{
    union { quint32 value; quint8 bytes[4]; } conv;
    copyLittleEndian(frame, offset, static_cast<int>(sizeof(conv.bytes)), conv.bytes);
    return conv.value;
}

qint32 toInt32(const QByteArray &frame, int offset)
{
    union { qint32 value; quint8 bytes[4]; } conv;
    copyLittleEndian(frame, offset, static_cast<int>(sizeof(conv.bytes)), conv.bytes);
    return conv.value;
}

float toFloat(const QByteArray &frame, int offset)
{
    union { float value; quint8 bytes[4]; } conv;
    copyLittleEndian(frame, offset, static_cast<int>(sizeof(conv.bytes)), conv.bytes);
    return conv.value;
}

double toDouble(const QByteArray &frame, int offset)
{
    union { double value; quint8 bytes[8]; } conv;
    copyLittleEndian(frame, offset, static_cast<int>(sizeof(conv.bytes)), conv.bytes);
    return conv.value;
}

double readValue(const QByteArray &frame, int offset, ValueType type)
{
    switch (type) {
    case ValueType::Uint16: return static_cast<double>(toUint16(frame, offset));
    case ValueType::Uint32: return static_cast<double>(toUint32(frame, offset));
    case ValueType::Int32:  return static_cast<double>(toInt32(frame, offset));
    case ValueType::Float:  return static_cast<double>(toFloat(frame, offset));
    case ValueType::Double: return toDouble(frame, offset);
    case ValueType::Uint8:
    default:
        return static_cast<double>(toUint8(frame, offset));
    }
}

} // namespace ByteCodec
