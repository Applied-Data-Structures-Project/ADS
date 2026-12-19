#pragma once

// letter_service.hpp
// Recommendation letters: a student asks an AUC doctor, the doctor sends or declines.
//
// Data structures:
//   HashMap<int, LetterRequest>       request id -> the request        (find any request in O(1))
//   HashMap<string, Vector<int>>      student email -> their request ids (at most 2)
//   HashMap<string, Queue<int>>       doctor email -> pending request ids, oldest first

#include <string>
#include "hashmap.hpp"
#include "queue.hpp"
#include "vector.hpp"
#include "models/application.hpp"
#include "repo/application_repo.hpp"
#include "services/notifier.hpp"
class LetterService {
public:
    explicit LetterService(ApplicationRepo& repo);

    // At start-up: fill the HashMaps and every doctor's Queue from the database.
    void loadAll();

        // Optional: email the doctor when asked, and the student when answered.
    // Without this (nullptr), no emails are sent - that is what the tests do.
    void setNotifier(Notifier* notifier, const std::string& siteUrl, const std::string& deadlineText);

    // A student asks a doctor. Returns the new request id, or -1 with the reason in error.
    // studentName is only used in the email to the doctor.
    int requestLetter(const std::string& studentEmail, const std::string& doctorName,
                      const std::string& doctorEmail, const std::string& now, std::string& error,
                      const std::string& studentName = "");

    // The doctor answers: send = true (with the letter) or false (declined).
    bool answer(int id, const std::string& doctorEmail, bool send, const std::string& letterText,
                const std::string& now, std::string& error);

    // The student takes back a request that is still Pending. Its slot is freed, so she
    // can ask someone else. O(1): the id stays in the doctor's queue and is skipped
    // later (lazy removal), exactly like an answered request.
    bool withdraw(int id, const std::string& studentEmail, std::string& error);

    // For the student's letters page.
    Vector<LetterRequest> lettersOf(const std::string& studentEmail) const;

    // Where a pending request is in its doctor's queue: 1 = next to be answered.
    // 0 if it is not pending. O(k) for a queue of k ids (one rotation).
    int queuePosition(int id);

    // For the doctor's page: pending requests, oldest first.
    Vector<LetterRequest> pendingFor(const std::string& doctorEmail);

    // For the doctor's page: requests this doctor already answered (sent or
    // declined), newest first. Goes over every request once: O(n log n) with the sort.
    Vector<LetterRequest> answeredBy(const std::string& doctorEmail) const;

    // Used by submit: has at least one doctor sent a letter?
    bool hasReceivedLetter(const std::string& studentEmail) const;

private:
    ApplicationRepo& repo;
    HashMap<int, LetterRequest> requests;
    HashMap<std::string, Vector<int>> byStudent;
    HashMap<std::string, Queue<int>> doctorQueue;

        Notifier* notifier = nullptr;
    std::string siteUrl;
    std::string deadlineText;

    static const int MAX_REQUESTS = 2;

    void emailDoctor(const LetterRequest& l, const std::string& studentName);
    void emailStudent(const LetterRequest& l);

    void cleanFront(const std::string& doctorEmail);
    static bool endsWith(const std::string& text, const std::string& ending);
};