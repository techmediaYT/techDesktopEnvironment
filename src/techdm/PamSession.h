#pragma once

#include <QString>

#include <security/pam_appl.h>

namespace techdm {

// Owns one authenticated PAM session from authentication through logout.
// The instance must live for the entire graphical session. Do not copy it.
class PamSession final
{
public:
    PamSession() = default;
    ~PamSession();

    PamSession(const PamSession &) = delete;
    PamSession &operator=(const PamSession &) = delete;

    bool authenticateAndOpen(const QString &username,
                             const QString &password,
                             const QString &tty,
                             QString *error = nullptr);
    void close();

    bool isOpen() const { return m_handle != nullptr && m_open; }
    QString username() const { return m_username; }

private:
    static int converse(int count, const pam_message **messages,
                        pam_response **responses, void *data);
    void endHandle(int status);

    pam_handle_t *m_handle = nullptr;
    QString m_username;
    bool m_credentialsEstablished = false;
    bool m_open = false;
};

} // namespace techdm
