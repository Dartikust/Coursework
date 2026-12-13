#pragma once

#include <filesystem>
#include <list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace coursework {
    inline constexpr char dataFile[] = "project_data.txt";

    class DataFileLock {
        struct Handle;
        std::unique_ptr<Handle> handle;

    public:
        explicit DataFileLock(std::filesystem::path path);
        ~DataFileLock();
        DataFileLock(const DataFileLock&) = delete;
        DataFileLock& operator=(const DataFileLock&) = delete;
    };

    struct ProjectData;

    enum class EditResult { updated, notFound, duplicateTitle };
    enum class AssignmentResult { updated, taskNotFound, studentNotMember };

    struct Results {
        std::string title;
        std::string description;
    };

    struct Task {
        std::string title;
        bool done;
        std::string description;
        int assigneeId = 0;
    };

    class Student {
        friend struct ProjectData;
        static int next_id;

        Student(int id, const std::string& name);

    public:
        const int id;
        std::string name;
        explicit Student(const std::string& name);
    };

    class Project {
        friend struct ProjectData;
        static int next_id;

        const int id;
        std::string title;
        bool completed = false;
        std::vector<std::pair<int, std::string>> members;
        std::vector<Task> tasks;
        std::vector<Results> results;

        Project(int id, const std::string& title);
        auto findMember(int studentId) const;
        bool setTaskStatus(const std::string& title, bool done);

    public:
        explicit Project(const std::string& title);
        int getId() const;
        const std::string& getTitle() const;
        const std::vector<std::pair<int, std::string>>& getMembers() const;
        const std::vector<Task>& getTasks() const;
        const std::vector<Results>& getResults() const;
        void rename(const std::string& title);
        bool isCompleted() const;
        void setCompleted(bool completed);

        bool addMember(const Student& student);
        bool addTask(const std::string& title, const std::string& description);
        bool addResult(const std::string& title, const std::string& description);

        EditResult editTask(const std::string& oldTitle, const std::string& title, const std::string& description);
        EditResult editResult(const std::string& oldTitle, const std::string& title, const std::string& description);
        AssignmentResult assignTask(const std::string& title, int studentId);

        bool deleteMember(const Student& student);
        bool deleteTask(const std::string& title);
        bool deleteResult(const std::string& title);

        bool taskdone(const std::string& title);
        bool taskundone(const std::string& title);

        void printId() const;
        void printMembers() const;
        void printTasks() const;
        void printResults() const;
    };

    struct ProjectData {
        std::vector<Student> students;
        std::list<Project> projects;

        const Student* findStudent(int id) const;
        bool hasProjectTitle(const std::string& title) const;
        void load(const std::filesystem::path& path);
        void save(const std::filesystem::path& path) const;
    };

} // namespace coursework
