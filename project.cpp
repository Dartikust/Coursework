#include "project.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace {
    template <class Entry>
    auto findByTitle(std::vector<Entry>& entries, const std::string& title) {
        return std::find_if(entries.begin(), entries.end(), [&title](const Entry& entry) {
            return entry.title == title;
        });
    }

    template <class Entry>
    coursework::EditResult editByTitle(std::vector<Entry>& entries, const std::string& oldTitle,
                                      const std::string& title, const std::string& description) {
        const auto entry = findByTitle(entries, oldTitle);
        if (entry == entries.end()) {
            return coursework::EditResult::notFound;
        }
        if (title != oldTitle && findByTitle(entries, title) != entries.end()) {
            return coursework::EditResult::duplicateTitle;
        }
        entry->title = title;
        entry->description = description;
        return coursework::EditResult::updated;
    }

    int allocateId(int& nextId) {
        if (nextId == std::numeric_limits<int>::max()) {
            throw std::overflow_error("No more IDs are available.");
        }
        return nextId++;
    }

    constexpr char fileHeader[] = "PROJECT_DATA_V1";

    bool readCount(std::istream& input, int& count) {
        return (input >> count) && count >= 0;
    }

    bool readText(std::istream& input, std::string& text) {
        input >> std::ws;
        return input.peek() == '"' && static_cast<bool>(input >> std::quoted(text));
    }

    bool readProjectContents(std::istream& input, coursework::Project& project, const coursework::ProjectData& data) {
        int count;
        if (!readCount(input, count)) {
            return false;
        }
        for (int i = 0; i < count; ++i) {
            int studentId;
            if (!(input >> studentId)) {
                return false;
            }
            const auto* student = data.findStudent(studentId);
            if (!student || !project.addMember(*student)) {
                return false;
            }
        }

        if (!readCount(input, count)) {
            return false;
        }
        for (int i = 0; i < count; ++i) {
            std::string title;
            std::string description;
            bool done;
            int assigneeId;
            if (!(input >> done >> assigneeId) || !readText(input, title) || title.empty()
                || !readText(input, description) || !project.addTask(title, description)
                || project.assignTask(title, assigneeId) != coursework::AssignmentResult::updated) {
                return false;
            }
            if (done) {
                project.taskdone(title);
            }
        }

        if (!readCount(input, count)) {
            return false;
        }
        for (int i = 0; i < count; ++i) {
            std::string title;
            std::string description;
            if (!readText(input, title) || title.empty() || !readText(input, description)
                || !project.addResult(title, description)) {
                return false;
            }
        }
        return true;
    }
}

namespace coursework {

    struct DataFileLock::Handle {
#ifdef _WIN32
        HANDLE value;

        explicit Handle(const std::filesystem::path& path) {
            value = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                                FILE_FLAG_DELETE_ON_CLOSE, nullptr);
            if (value == INVALID_HANDLE_VALUE) {
                throw std::runtime_error("Could not lock the data file. Check for another running instance.");
            }
        }

        ~Handle() { CloseHandle(value); }
#else
        int value;

        explicit Handle(const std::filesystem::path& path) {
            value = open(path.c_str(), O_CREAT | O_WRONLY, 0600);
            if (value == -1) {
                throw std::runtime_error("Could not open the data lock file.");
            }
            if (flock(value, LOCK_EX | LOCK_NB) != 0) {
                close(value);
                throw std::runtime_error("Could not lock the data file. Check for another running instance.");
            }
        }

        ~Handle() { close(value); }
#endif
    };

    DataFileLock::DataFileLock(std::filesystem::path path) {
        path += ".lock";
        handle = std::make_unique<Handle>(path);
    }

    DataFileLock::~DataFileLock() = default;

    int Student::next_id = 1;
    Student::Student(const std::string& name): Student(allocateId(next_id), name) {}
    Student::Student(int id, const std::string& name): id(id), name(name) {}

    int Project::next_id = 1;
    Project::Project(const std::string& title): Project(allocateId(next_id), title) {}
    Project::Project(int id, const std::string& title): id(id), title(title) {}

    int Project::getId() const {
        return id;
    }

    const std::string& Project::getTitle() const {
        return title;
    }

    const std::vector<std::pair<int, std::string>>& Project::getMembers() const {
        return members;
    }

    const std::vector<Task>& Project::getTasks() const {
        return tasks;
    }

    const std::vector<Results>& Project::getResults() const {
        return results;
    }

    void Project::rename(const std::string& title) {
        this->title = title;
    }

    bool Project::isCompleted() const {
        return completed;
    }

    void Project::setCompleted(bool completed) {
        this->completed = completed;
    }

    auto Project::findMember(int studentId) const {
        return std::find_if(members.begin(), members.end(), [studentId](const auto& member) {
            return member.first == studentId;
        });
    }

    bool Project::addMember(const Student& student) {
        if (findMember(student.id) != members.end()) {
            return false;
        }
        members.emplace_back(student.id, student.name);
        return true;
    }

    bool Project::addTask(const std::string& title, const std::string& description) {
        if (findByTitle(tasks, title) != tasks.end()) {
            return false;
        }
        tasks.push_back({title, false, description});
        return true;
    }

    bool Project::addResult(const std::string& title, const std::string& description) {
        if (findByTitle(results, title) != results.end()) {
            return false;
        }
        results.push_back({title, description});
        return true;
    }

    EditResult Project::editTask(const std::string& oldTitle, const std::string& title, const std::string& description) {
        return editByTitle(tasks, oldTitle, title, description);
    }

    EditResult Project::editResult(const std::string& oldTitle, const std::string& title, const std::string& description) {
        return editByTitle(results, oldTitle, title, description);
    }

    AssignmentResult Project::assignTask(const std::string& title, int studentId) {
        const auto task = findByTitle(tasks, title);
        if (task == tasks.end()) {
            return AssignmentResult::taskNotFound;
        }
        if (studentId != 0 && findMember(studentId) == members.end()) {
            return AssignmentResult::studentNotMember;
        }
        task->assigneeId = studentId;
        return AssignmentResult::updated;
    }

    bool Project::deleteMember(const Student& student) {
        const auto member = findMember(student.id);
        if (member == members.end()) {
            return false;
        }
        members.erase(member);
        for (Task& task : tasks) {
            if (task.assigneeId == student.id) {
                task.assigneeId = 0;
            }
        }
        return true;
    }

    bool Project::deleteTask(const std::string& title) {
        const auto task = findByTitle(tasks, title);
        if (task == tasks.end()) {
            return false;
        }
        tasks.erase(task);
        return true;
    }

    bool Project::deleteResult(const std::string& title) {
        const auto result = findByTitle(results, title);
        if (result == results.end()) {
            return false;
        }
        results.erase(result);
        return true;
    }

    bool Project::setTaskStatus(const std::string& title, bool done) {
        const auto task = findByTitle(tasks, title);
        if (task == tasks.end()) {
            return false;
        }
        task->done = done;
        return true;
    }

    bool Project::taskdone(const std::string& title) {
        return setTaskStatus(title, true);
    }

    bool Project::taskundone(const std::string& title) {
        return setTaskStatus(title, false);
    }

    void Project::printId() const {
        std::cout << "Project id: " << id << '\n';
    }

    void Project::printMembers() const {
        std::cout << "Members:\n";
        for (const auto& [studentId, name] : members) {
            std::cout << '\t' << studentId << ' ' << name << '\n';
        }
    }

    void Project::printTasks() const {
        std::cout << "Tasks:\n";
        for (const Task& task : tasks) {
            std::cout << '\t' << task.title << (task.done ? " [done]" : " [open]");
            const auto assignee = findMember(task.assigneeId);
            if (assignee != members.end()) {
                std::cout << " - Assignee: " << assignee->first << ' ' << assignee->second;
            }
            std::cout << "\n\t\t" << task.description << '\n';
        }
    }

    void Project::printResults() const {
        std::cout << "Results:\n";
        for (const Results& result : results) {
            std::cout << '\t' << result.title << "\n\t\t" << result.description << '\n';
        }
    }

    const Student* ProjectData::findStudent(int id) const {
        const auto student = std::find_if(students.begin(), students.end(), [id](const Student& entry) {
            return entry.id == id;
        });
        return student == students.end() ? nullptr : &*student;
    }

    Project* ProjectData::findProject(int id) {
        const auto project = std::find_if(projects.begin(), projects.end(), [id](const Project& entry) {
            return entry.getId() == id;
        });
        return project == projects.end() ? nullptr : &*project;
    }

    void ProjectData::load(const std::filesystem::path& path) {
        if (!std::filesystem::exists(path)) {
            return;
        }
        std::ifstream input(path, std::ios::binary);
        if (!input) {
            throw std::runtime_error("Could not open " + path.string() + '.');
        }

        const std::runtime_error invalidFile("Invalid data in " + path.string() + '.');
        ProjectData restored;
        std::string header;
        int nextStudentId;
        int nextProjectId;
        int count;
        if (!(input >> header >> nextStudentId >> nextProjectId) || header != fileHeader
            || nextStudentId <= 0 || nextProjectId <= 0 || !readCount(input, count)) {
            throw invalidFile;
        }

        int previousId = 0;
        for (int i = 0; i < count; ++i) {
            int id;
            std::string name;
            if (!(input >> id) || id <= previousId || id >= nextStudentId
                || !readText(input, name) || name.empty()) {
                throw invalidFile;
            }
            restored.students.push_back(Student(id, name));
            previousId = id;
        }

        if (!readCount(input, count)) {
            throw invalidFile;
        }
        previousId = 0;
        for (int i = 0; i < count; ++i) {
            int id;
            bool completed;
            std::string title;
            if (!(input >> id >> completed) || id <= previousId || id >= nextProjectId
                || !readText(input, title) || title.empty()) {
                throw invalidFile;
            }
            Project project(id, title);
            project.setCompleted(completed);
            if (!readProjectContents(input, project, restored)) {
                throw invalidFile;
            }
            restored.projects.push_back(std::move(project));
            previousId = id;
        }

        input >> std::ws;
        if (!input.eof() || input.bad()) {
            throw invalidFile;
        }
        students.swap(restored.students);
        projects.swap(restored.projects);
        Student::next_id = nextStudentId;
        Project::next_id = nextProjectId;
    }

    void ProjectData::save(const std::filesystem::path& path) const {
        auto temporaryPath = path;
        temporaryPath += ".tmp." + std::to_string(std::random_device{}());
        const std::runtime_error writeError("Could not write " + temporaryPath.string() + '.');

        try {
            std::ofstream output(temporaryPath, std::ios::binary);
            if (!output) {
                throw writeError;
            }
            output << fileHeader << '\n' << Student::next_id << ' ' << Project::next_id << '\n';
            output << students.size() << '\n';
            for (const Student& student : students) {
                output << student.id << ' ' << std::quoted(student.name) << '\n';
            }
            output << projects.size() << '\n';
            for (const Project& project : projects) {
                output << project.id << ' ' << project.completed << ' ' << std::quoted(project.title) << '\n';
                output << project.members.size() << '\n';
                for (const auto& member : project.members) {
                    output << member.first << '\n';
                }
                output << project.tasks.size() << '\n';
                for (const Task& task : project.tasks) {
                    output << task.done << ' ' << task.assigneeId << ' '
                           << std::quoted(task.title) << ' ' << std::quoted(task.description) << '\n';
                }
                output << project.results.size() << '\n';
                for (const Results& result : project.results) {
                    output << std::quoted(result.title) << ' ' << std::quoted(result.description) << '\n';
                }
            }
            output.close();
            if (!output) {
                throw writeError;
            }
            std::filesystem::rename(temporaryPath, path);
        } catch (...) {
            std::error_code ignored;
            std::filesystem::remove(temporaryPath, ignored);
            throw;
        }
    }
} // namespace coursework
