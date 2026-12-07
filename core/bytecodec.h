#ifndef CORE_BYTECODEC_H
#define CORE_BYTECODEC_H

#include <QByteArray>
#include <QString>

/*==============================================================================
 * ByteCodec —— 字节编解码工具
 *
 * 只做纯计算，不依赖任何界面控件，方便单独测试与复用：
 *   1. 收发文本与字节流之间的编码转换（ASCII / HEX / UTF-8 / GBK）
 *   2. 从数据帧中按小端序还原有效数据
 *============================================================================*/
namespace ByteCodec {

/*============================收发文本编码格式============================*/
enum class TextFormat {
    Ascii,      // 单字节，按 Latin1 处理
    Hex,        // 十六进制字符串，字节间以空格分隔
    Utf8,
    Gbk
};

/*============================有效数据类型===============================*/
enum class ValueType {
    Uint8,
    Uint16,
    Uint32,
    Int32,
    Float,
    Double
};

/*============================下拉框文本 → 枚举==========================*/
// 未识别的文本按默认值处理，保证与界面永远匹配得上
TextFormat textFormatFromText(const QString &text);     // 默认 Ascii
ValueType  valueTypeFromText(const QString &text);      // 默认 Uint8

/*============================字节 ↔ 文本===============================*/
QString formatHex(const QByteArray &data);                                  // AA BB CC
QByteArray encodeText(const QString &text, TextFormat format);              // 文本 → 字节（发送）
QString    decodeBytes(const QByteArray &data, TextFormat format);          // 字节 → 文本（接收）

/*============================小端数值还原===============================*/
// offset 为有效数据在帧中的起始下标；数据不足时返回 0
double readValue(const QByteArray &frame, int offset, ValueType type);

quint8  toUint8 (const QByteArray &frame, int offset);
quint16 toUint16(const QByteArray &frame, int offset);
quint32 toUint32(const QByteArray &frame, int offset);
qint32  toInt32 (const QByteArray &frame, int offset);
float   toFloat (const QByteArray &frame, int offset);
double  toDouble(const QByteArray &frame, int offset);

} // namespace ByteCodec

#endif // CORE_BYTECODEC_H
