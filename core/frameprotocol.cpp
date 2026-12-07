#include "frameprotocol.h"

/*================================ FrameFormat ================================*/
int FrameFormat::dataOffset() const
{
    return head.size() + kLengthFieldSize;
}

int FrameFormat::checksumOffset() const
{
    return dataOffset() + dataLength;
}

int FrameFormat::frameLength() const
{
    return head.size() + kLengthFieldSize + dataLength + kChecksumFieldSize + tail.size();
}

bool FrameFormat::isValid() const
{
    // 包头不能为空，数据长度必须为正，且整帧要能容纳包头、长度、校验、包尾
    if (head.isEmpty() || dataLength <= 0) {
        return false;
    }
    return frameLength() > head.size();
}

/*================================ FrameParser ================================*/
void FrameParser::setFormat(const FrameFormat &format)
{
    if (format.head != m_format.head
        || format.tail != m_format.tail
        || format.dataLength != m_format.dataLength
        || format.checksum != m_format.checksum) {
        m_buffer.clear();               // 帧格式变了，旧残余数据已经没有意义
    }
    m_format = format;
}

void FrameParser::clear()
{
    m_buffer.clear();
}

QList<QByteArray> FrameParser::feed(const QByteArray &chunk)
{
    return feed(chunk, nullptr);
}

QList<QByteArray> FrameParser::feed(const QByteArray &chunk, int *droppedBytes)
{
    QList<QByteArray> frames;

    m_lastDropped.clear();
    m_droppedThisFeed = 0;

    if (!m_format.isValid()) {
        noteDrop(m_buffer);
        m_buffer.clear();
        if (droppedBytes != nullptr) {
            *droppedBytes = m_droppedThisFeed;
        }
        return frames;
    }

    m_buffer.append(chunk);

    const int frameLen = m_format.frameLength();
    const int headLen  = m_format.head.size();

    while (m_buffer.size() >= frameLen) {
        // 1.# 找包头
        const int pos = m_buffer.indexOf(m_format.head);
        if (pos < 0) {
            // 没有包头：只保留可能是半个包头的那段尾部字节，其余丢弃
            const int count = m_buffer.size() - headLen + 1;
            noteDrop(m_buffer.left(count));
            m_buffer.remove(0, count);
            break;
        }
        if (pos > 0) {
            noteDrop(m_buffer.left(pos));   // 丢弃包头之前的无效数据
            m_buffer.remove(0, pos);
        }
        if (m_buffer.size() < frameLen) {
            break;                          // 不足一帧，等下次数据
        }

        // 2.# 校验整帧
        const QByteArray frame = m_buffer.left(frameLen);
        if (isValidFrame(frame)) {
            m_buffer.remove(0, frameLen);
            frames.append(frame);
        } else {
            noteDrop(m_buffer.left(1));     // 校验失败：错开 1 字节重新找包头
            m_buffer.remove(0, 1);
        }
    }

    if (droppedBytes != nullptr) {
        *droppedBytes = m_droppedThisFeed;
    }
    return frames;
}

void FrameParser::noteDrop(const QByteArray &bytes)
{
    if (bytes.isEmpty()) {
        return;
    }
    m_droppedThisFeed += static_cast<int>(bytes.size());

    // 诊断只保留最后 kDroppedKeep 个字节，避免无限制增长
    m_lastDropped.append(bytes);
    if (m_lastDropped.size() > kDroppedKeep) {
        m_lastDropped = m_lastDropped.right(kDroppedKeep);
    }
}

bool FrameParser::isValidFrame(const QByteArray &frame) const
{
    if (!m_format.isValid() || frame.size() != m_format.frameLength()) {
        return false;
    }

    // 1.# 长度字段
    if (static_cast<quint8>(frame.at(m_format.head.size()))
        != static_cast<quint8>(m_format.dataLength)) {
        return false;
    }

    // 2.# 包头 / 包尾
    if (!frame.startsWith(m_format.head)) {
        return false;
    }
    if (!m_format.tail.isEmpty() && !frame.endsWith(m_format.tail)) {
        return false;
    }

    // 3.# 校验字节
    quint8 check = 0;
    const int begin = m_format.dataOffset();
    for (int i = 0; i < m_format.dataLength; ++i) {
        const quint8 byte = static_cast<quint8>(frame.at(begin + i));
        if (m_format.checksum == ChecksumMode::Xor) {
            check ^= byte;
        } else {
            check += byte;
        }
    }
    return static_cast<quint8>(frame.at(m_format.checksumOffset())) == check;
}
