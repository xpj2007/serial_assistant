#ifndef CORE_FRAMEPROTOCOL_H
#define CORE_FRAMEPROTOCOL_H

#include <QByteArray>
#include <QList>

/*==============================================================================
 * 数据帧协议
 *
 * 帧格式（固定）：
 *   [包头 head] [有效数据长度 1B] [有效数据 N B] [校验 1B] [包尾 tail]
 *
 * FrameFormat 只描述"怎么解析"，FrameParser 负责"累积字节流并切出完整帧"。
 * 两者都不依赖界面控件。
 *============================================================================*/

/*============================校验方式===================================*/
enum class ChecksumMode {
    Xor,        // 异或校验
    Sum         // 累加和校验
};

/*============================帧格式描述=================================*/
class FrameFormat
{
public:
    static constexpr int kLengthFieldSize   = 1;    // 长度字段字节数
    static constexpr int kChecksumFieldSize = 1;    // 校验字段字节数

    QByteArray   head;                              // 包头
    QByteArray   tail;                              // 包尾
    int          dataLength = 4;                    // 有效数据字节数
    ChecksumMode checksum   = ChecksumMode::Xor;    // 校验方式

    int  dataOffset() const;                        // 有效数据起始下标
    int  checksumOffset() const;                    // 校验字节下标
    int  frameLength() const;                       // 整帧长度
    bool isValid() const;                           // 帧长至少能容纳包头等必要字段
};

/*============================字节流切帧器===============================*/
class FrameParser
{
public:
    static constexpr int kDroppedKeep = 32;         // 诊断信息最多保留的字节数

    FrameParser() = default;

    void setFormat(const FrameFormat &format);
    const FrameFormat &format() const { return m_format; }

    void clear();                                   // 丢弃未解析的残余字节
    QByteArray pending() const { return m_buffer; }

    // 追加新收到的字节，返回本次切出的所有校验通过的完整帧
    QList<QByteArray> feed(const QByteArray &chunk);
    // 同上，同时输出本次被丢弃的字节数（用于界面提示"为什么没收到"）
    QList<QByteArray> feed(const QByteArray &chunk, int *droppedBytes);

    // 最近一次 feed 中被丢弃的字节（最多 kDroppedKeep 个），供诊断显示
    QByteArray lastDroppedBytes() const { return m_lastDropped; }

private:
    bool isValidFrame(const QByteArray &frame) const;
    void noteDrop(const QByteArray &bytes);

    FrameFormat m_format;
    QByteArray  m_buffer;

    QByteArray  m_lastDropped;                      // 本次 feed 丢弃的字节（截断）
    int         m_droppedThisFeed = 0;              // 本次 feed 丢弃的字节数
};

#endif // CORE_FRAMEPROTOCOL_H
