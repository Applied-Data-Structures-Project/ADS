#pragma once

// smtp_notifier.hpp
// Sends real emails via the SvelteKit Node.js email relay (POST /api/internal/email),
// avoiding any C++ TLS / libcurl OS dependencies on Windows, macOS, and Linux.
// Lives in server/, not src/, so the services and tests stay isolated from HTTP.
//
// Settings come from environment variables (never put passwords in the code):
//   SMTP_USER           the sending account, e.g. aucexchange.demo@gmail.com
//   SMTP_PASS           its app password
//   SITE_URL            base URL of the SvelteKit server (default http://localhost:5173)
//   EMAIL_RELAY_URL     optional override for <SITE_URL>/api/internal/email
//   EMAIL_RELAY_SECRET  optional shared secret (defaults to hash derived from SMTP credentials)
// If SMTP_USER is empty (or the frontend server is offline), emails are printed in the terminal.

#include <condition_variable>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include "services/notifier.hpp"

class SmtpNotifier : public Notifier {
public:
    SmtpNotifier();   // reads the environment variables and starts background worker
    ~SmtpNotifier() override;
    SmtpNotifier(const SmtpNotifier&) = delete;
    SmtpNotifier& operator=(const SmtpNotifier&) = delete;
    bool send(const std::string& to, const std::string& subject, const std::string& body) override;
    bool configured() const { return !user.empty(); }

private:
    struct EmailJob {
        std::string to;
        std::string subject;
        std::string body;
    };

    void workerLoop();
    bool sendNow(const std::string& to, const std::string& subject, const std::string& body) const;

    std::string relayUrl;
    std::string user;
    std::string pass;
    std::string relaySecret;

    std::mutex queueMutex;
    std::condition_variable queueCv;
    std::queue<EmailJob> jobs;
    bool stopping = false;
    std::thread worker;
};
