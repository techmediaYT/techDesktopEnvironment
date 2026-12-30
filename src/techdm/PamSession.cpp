#include "PamSession.h"

#include <QByteArray>
#include <QVector>

#include <cstdlib>
#include <cstring>

namespace techdm {
namespace {

struct ConversationData
{
    QByteArray username;
    QByteArray password;
};

void wipe(QByteArray &value)
{
    // QByteArray::fill overwrites the owned buffer before it is released.
    // Avoid making extra password copies anywhere in this path.
    if (!value.isEmpty())
        value.fill('\0');
    value.clear();
}

} // namespace

PamSession::~PamSession()
{
    close();
}

int PamSession::converse(int count, const pam_message **messages,
                         pam_response **responses, void *data)
{
    if (!messages || !responses || !data || count <= 0 || count > PAM_MAX_NUM_MSG)
        return PAM_CONV_ERR;

    auto *context = static_cast<ConversationData *>(data);
    auto *reply = static_cast<pam_response *>(
        std::calloc(static_cast<size_t>(count), sizeof(pam_response)));
    if (!reply)
        return PAM_BUF_ERR;

    for (int i = 0; i < count; ++i) {
        if (!messages[i]) {
            for (int j = 0; j < count; ++j)
                std::free(reply[j].resp);
            std::free(reply);
            return PAM_CONV_ERR;
        }

        const char *answer = nullptr;
        switch (messages[i]->msg_style) {
        case PAM_PROMPT_ECHO_ON:
            answer = context->username.constData();
            break;
        case PAM_PROMPT_ECHO_OFF:
            answer = context->password.constData();
            break;
        case PAM_TEXT_INFO:
        case PAM_ERROR_MSG:
            // This non-interactive backend intentionally does not display
            // PAM informational text. The greeter can add a message channel
            // later without allowing PAM to write arbitrary terminal output.
            reply[i].resp = nullptr;
            continue;
        default:
            for (int j = 0; j < count; ++j)
                std::free(reply[j].resp);
            std::free(reply);
            return PAM_CONV_ERR;
        }

        const size_t length = std::strlen(answer);
        reply[i].resp = static_cast<char *>(std::malloc(length + 1));
        if (!reply[i].resp) {
            for (int j = 0; j < count; ++j)
                std::free(reply[j].resp);
            std::free(reply);
            return PAM_BUF_ERR;
        }
        std::memcpy(reply[i].resp, answer, length + 1);
        reply[i].resp_retcode = 0;
    }

    *responses = reply;
    return PAM_SUCCESS;
}

bool PamSession::authenticateAndOpen(const QString &username,
                                     const QString &password,
                                     const QString &tty,
                                     QString *error)
{
    close();

    const QString cleanUser = username.trimmed();
    if (cleanUser.isEmpty() || cleanUser.contains(QChar::Null)
        || password.contains(QChar::Null)) {
        if (error) *error = QStringLiteral("Invalid login credentials.");
        return false;
    }

    ConversationData context{
        cleanUser.toUtf8(),
        password.toUtf8()
    };

    const QByteArray serviceName("techdm");
    const struct pam_conv conversation = {&PamSession::converse, &context};
    pam_handle_t *handle = nullptr;
    int status = pam_start(serviceName.constData(), context.username.constData(),
                           &conversation, &handle);
    if (status != PAM_SUCCESS) {
        wipe(context.password);
        if (error) *error = QStringLiteral("The system authentication service is unavailable.");
        return false;
    }

    if (!tty.isEmpty()) {
        const QByteArray ttyBytes = tty.toUtf8();
        status = pam_set_item(handle, PAM_TTY, ttyBytes.constData());
    }
    if (status == PAM_SUCCESS)
        status = pam_authenticate(handle, PAM_SILENT);
    if (status == PAM_SUCCESS)
        status = pam_acct_mgmt(handle, PAM_SILENT);
    if (status == PAM_SUCCESS)
        status = pam_setcred(handle, PAM_ESTABLISH_CRED);
    const bool credentialsEstablished = status == PAM_SUCCESS;
    if (status == PAM_SUCCESS)
        status = pam_open_session(handle, 0);

    // Destroy the in-memory password as soon as PAM has completed its
    // authentication conversation. PAM owns its own response buffers.
    wipe(context.password);

    if (status != PAM_SUCCESS) {
        if (credentialsEstablished)
            pam_setcred(handle, PAM_DELETE_CRED);
        pam_end(handle, status);
        if (error) *error = QStringLiteral("Login failed. Check your username, password, and account status.");
        return false;
    }

    m_handle = handle;
    m_username = cleanUser;
    m_credentialsEstablished = true;
    m_open = true;
    if (error) error->clear();
    return true;
}

void PamSession::close()
{
    if (!m_handle)
        return;

    if (m_open)
        pam_close_session(m_handle, 0);
    if (m_credentialsEstablished)
        pam_setcred(m_handle, PAM_DELETE_CRED);

    endHandle(PAM_SUCCESS);
    m_username.clear();
    m_open = false;
    m_credentialsEstablished = false;
}

void PamSession::endHandle(int status)
{
    if (!m_handle)
        return;
    pam_end(m_handle, status);
    m_handle = nullptr;
}

} // namespace techdm
