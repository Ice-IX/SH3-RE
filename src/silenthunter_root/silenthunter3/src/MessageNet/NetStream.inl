// NetStream.inl - CNetStream's serialisers (included at the end of Message.cpp).
#ifndef MESSAGENET_NETSTREAM_INL
#define MESSAGENET_NETSTREAM_INL

namespace MsgNet {

// unsigned char (0x100033f0) and unsigned short (0x10003460, big-endian).  The sizeof tests
// are folded; a template, not two overloads: as template instances they are compiled after the
// tree members _Max.._Dec, as in the original, and BeginBuffers/Send (callers) are deferred.
template <class T> bool CNetStream::Serialize(T &v)
{
    if (m_writing) {
        T c = v;
        if (m_error)
            return false;
        if (m_pos + sizeof(T) > m_size) {
            m_error = true;
            return false;
        }
        if (sizeof(T) == 1) {
            m_buf[m_pos] = (unsigned char)c;
        } else {
            unsigned char *p = m_buf + m_pos;
            p[0] = (unsigned char)((unsigned int)c >> 8);
            p[1] = (unsigned char)c;
        }
        m_pos += sizeof(T);
        return true;
    }
    if (m_error)
        return false;
    if (m_pos + sizeof(T) > m_size) {
        m_error = true;
        return false;
    }
    if (sizeof(T) == 1) {
        v = (T)m_buf[m_pos];
    } else {
        unsigned short c = *(unsigned short *)(m_buf + m_pos);
        ((unsigned char *)&v)[0] = (unsigned char)(c >> 8);
        ((unsigned char *)&v)[1] = (unsigned char)c;
    }
    m_pos += sizeof(T);
    return true;
}

} // namespace MsgNet

#endif
