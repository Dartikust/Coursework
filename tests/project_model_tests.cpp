#include "project.hpp"

#include <QTemporaryDir>
#include <QtTest>

#include <fstream>
#include <stdexcept>

using namespace coursework;

class ProjectModelTests : public QObject {
    Q_OBJECT

private slots:
    void managesMembershipAndAssignments();
    void editsTasksAndKeepsTheirState();
    void editsResultsAndRejectsDuplicateTitles();
    void findsStudentsAndManagesProjectStatus();
    void savesAndRestoresProjects();
    void rejectsInvalidData_data();
    void rejectsInvalidData();
    void reportsSaveErrors();
    void locksDataUntilTheOwnerReleasesIt();
};

void ProjectModelTests::managesMembershipAndAssignments() {
    Project project("Planner");
    Project otherProject("Survey");
    const Student member("Anna");
    const Student otherStudent("Vera");
    QVERIFY(project.addMember(member));
    QVERIFY(otherProject.addMember(member));
    QVERIFY(!project.addMember(member));
    QVERIFY(!project.deleteMember(otherStudent));

    QCOMPARE(project.assignTask("Unknown", member.id), AssignmentResult::taskNotFound);
    QVERIFY(project.addTask("Draft", ""));
    QCOMPARE(project.assignTask("Draft", otherStudent.id), AssignmentResult::studentNotMember);
    QCOMPARE(project.assignTask("Draft", member.id), AssignmentResult::updated);
    QCOMPARE(project.getTasks().front().assigneeId, member.id);
    QCOMPARE(project.assignTask("Draft", 0), AssignmentResult::updated);
    QCOMPARE(project.getTasks().front().assigneeId, 0);

    QVERIFY(project.addMember(otherStudent));
    QVERIFY(project.addTask("Review", ""));
    QCOMPARE(project.assignTask("Draft", member.id), AssignmentResult::updated);
    QCOMPARE(project.assignTask("Review", otherStudent.id), AssignmentResult::updated);
    QVERIFY(project.deleteMember(member));
    QCOMPARE(project.getTasks()[0].assigneeId, 0);
    QCOMPARE(project.getTasks()[1].assigneeId, otherStudent.id);
    QCOMPARE(otherProject.getMembers().size(), std::size_t{1});
}

void ProjectModelTests::editsTasksAndKeepsTheirState() {
    Project project("Planner");
    const Student student("Anna");
    QVERIFY(project.addMember(student));
    QVERIFY(project.addTask("Draft", "First version"));
    QVERIFY(project.addTask("Review", ""));
    QVERIFY(!project.addTask("Review", "Duplicate"));
    QVERIFY(!project.taskdone("Unknown"));
    QVERIFY(!project.getTasks().front().done);
    QCOMPARE(project.assignTask("Draft", student.id), AssignmentResult::updated);
    QVERIFY(project.taskdone("Draft"));

    QCOMPARE(project.editTask("Unknown", "Updated", ""), EditResult::notFound);
    QCOMPARE(project.editTask("Draft", "Review", ""), EditResult::duplicateTitle);
    QCOMPARE(project.editTask("Draft", "Updated", "New description"), EditResult::updated);
    const auto& task = project.getTasks().front();
    QCOMPARE(task.title, std::string("Updated"));
    QCOMPARE(task.description, std::string("New description"));
    QVERIFY(task.done);
    QCOMPARE(task.assigneeId, student.id);
    QVERIFY(project.taskundone("Updated"));
    QVERIFY(!task.done);
    QVERIFY(!project.deleteTask("Unknown"));
    QVERIFY(project.deleteTask("Updated"));
    QCOMPARE(project.getTasks().front().title, std::string("Review"));
}

void ProjectModelTests::editsResultsAndRejectsDuplicateTitles() {
    Project project("Planner");
    QVERIFY(project.addResult("Draft", ""));
    QVERIFY(project.addResult("Slides", ""));
    QVERIFY(!project.addResult("Slides", "Duplicate"));
    QCOMPARE(project.editResult("Unknown", "Report", ""), EditResult::notFound);
    QCOMPARE(project.editResult("Draft", "Slides", ""), EditResult::duplicateTitle);
    QCOMPARE(project.editResult("Draft", "Report", "Final"), EditResult::updated);
    QCOMPARE(project.getResults().front().title, std::string("Report"));
    QCOMPARE(project.getResults().front().description, std::string("Final"));
    QVERIFY(!project.deleteResult("Draft"));
    QVERIFY(project.deleteResult("Report"));
    QCOMPARE(project.getResults().front().title, std::string("Slides"));
}

void ProjectModelTests::findsStudentsAndManagesProjectStatus() {
    ProjectData data;
    data.students.emplace_back("Anna");
    data.projects.emplace_back("Planner");
    const int studentId = data.students.front().id;
    QCOMPARE(data.findStudent(studentId), &data.students.front());
    QVERIFY(data.findStudent(0) == nullptr);
    auto& project = data.projects.front();
    const int projectId = project.getId();
    QCOMPARE(data.findProject(projectId), &project);
    QVERIFY(data.findProject(0) == nullptr);
    QVERIFY(!project.isCompleted());
    QVERIFY(project.addTask("Draft", ""));
    project.setCompleted(true);
    QVERIFY(project.isCompleted());
    QVERIFY(!project.getTasks().front().done);
    project.rename("Survey");
    QCOMPARE(data.findProject(projectId), &project);
    QCOMPARE(project.getTitle(), std::string("Survey"));
    project.setCompleted(false);
    QVERIFY(!project.isCompleted());
}

void ProjectModelTests::savesAndRestoresProjects() {
    const QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = std::filesystem::u8path(directory.filePath("projects.txt").toStdString());
    ProjectData data;
    data.load(path);
    QVERIFY(data.projects.empty());
    data.students.emplace_back("Anna");
    data.projects.emplace_back("Planner");
    auto& project = data.projects.front();
    const int studentId = data.students.front().id;
    const int projectId = project.getId();
    const std::string description = "First line\nSecond line with \"quotes\" and a \\ backslash";
    QVERIFY(project.addMember(data.students.front()));
    QVERIFY(project.addTask("Draft", description));
    QVERIFY(project.addTask("Review", ""));
    QVERIFY(project.taskdone("Draft"));
    QCOMPARE(project.assignTask("Draft", studentId), AssignmentResult::updated);
    QVERIFY(project.addResult("Report", "Ready"));
    project.setCompleted(true);
    data.save(path);

    ProjectData restored;
    restored.load(path);
    QCOMPARE(restored.students.size(), std::size_t{1});
    QCOMPARE(restored.projects.size(), std::size_t{1});
    auto& saved = restored.projects.front();
    QCOMPARE(saved.getId(), projectId);
    QVERIFY(saved.isCompleted());
    QCOMPARE(saved.getMembers().front().first, studentId);
    QCOMPARE(saved.getMembers().front().second, std::string("Anna"));
    QCOMPARE(saved.getTasks().front().description, description);
    QVERIFY(saved.getTasks().front().done);
    QCOMPARE(saved.getTasks().front().assigneeId, studentId);
    QVERIFY(!saved.getTasks().back().done);
    QCOMPARE(saved.getTasks().back().assigneeId, 0);
    QCOMPARE(saved.getResults().front().description, std::string("Ready"));

    restored.students.emplace_back("Vera");
    restored.projects.emplace_back("Survey");
    QCOMPARE(restored.students.back().id, studentId + 1);
    const int secondProjectId = restored.projects.back().getId();
    QCOMPARE(secondProjectId, projectId + 1);
    saved.rename("Survey");
    restored.save(path);
    data.load(path);
    QCOMPARE(data.projects.size(), std::size_t{2});
    const auto* firstProject = data.findProject(projectId);
    const auto* secondProject = data.findProject(secondProjectId);
    QVERIFY(firstProject && secondProject && firstProject != secondProject);
    QCOMPARE(firstProject->getTitle(), std::string("Survey"));
    QCOMPARE(secondProject->getTitle(), firstProject->getTitle());
    QCOMPARE(firstProject->getTasks().size(), std::size_t{2});
    QVERIFY(secondProject->getTasks().empty());
}

void ProjectModelTests::rejectsInvalidData_data() {
    QTest::addColumn<QByteArray>("fileContent");
    QTest::newRow("bad version") << QByteArray("PROJECT_DATA_V2 2 2 0 0");
    QTest::newRow("negative count") << QByteArray("PROJECT_DATA_V1 2 2 -1");
    QTest::newRow("duplicate student ID") << QByteArray(R"(PROJECT_DATA_V1 2 2 2 1 "Anna" 1 "Vera" 0)");
    QTest::newRow("duplicate project ID") << QByteArray(R"(PROJECT_DATA_V1 1 2 0 2 1 0 "Planner" 0 0 0 1 0 "Survey" 0 0 0)");
    QTest::newRow("unquoted name") << QByteArray("PROJECT_DATA_V1 2 2 1 1 Anna 0");
    QTest::newRow("unknown member") << QByteArray(R"(PROJECT_DATA_V1 3 2 1 1 "Anna" 1 1 0 "Planner" 1 2 0 0)");
    QTest::newRow("duplicate member") << QByteArray(R"(PROJECT_DATA_V1 2 2 1 1 "Anna" 1 1 0 "Planner" 2 1 1 0 0)");
    QTest::newRow("invalid assignee") << QByteArray(R"(PROJECT_DATA_V1 2 2 1 1 "Anna" 1 1 0 "Planner" 0 1 0 1 "Draft" "" 0)");
    QTest::newRow("truncated project") << QByteArray(R"(PROJECT_DATA_V1 2 2 0 1 1 0 "Planner" 0 0)");
    QTest::newRow("trailing data") << QByteArray("PROJECT_DATA_V1 2 2 0 0 extra");
}

void ProjectModelTests::rejectsInvalidData() {
    QFETCH(QByteArray, fileContent);
    const QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = std::filesystem::u8path(directory.filePath("invalid.txt").toStdString());
    std::ofstream file(path, std::ios::binary);
    file << fileContent.constData();
    file.close();
    QVERIFY(file.good());

    ProjectData data;
    data.students.emplace_back("Anna");
    data.projects.emplace_back("Preserved");
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, data.load(path));
    QCOMPARE(data.students.front().name, std::string("Anna"));
    QCOMPARE(data.projects.front().getTitle(), std::string("Preserved"));
}

void ProjectModelTests::reportsSaveErrors() {
    const QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = std::filesystem::u8path(directory.filePath("missing/projects.txt").toStdString());
    const ProjectData data;
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, data.save(path));
    QVERIFY(!std::filesystem::exists(path));
}

void ProjectModelTests::locksDataUntilTheOwnerReleasesIt() {
    const QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path = std::filesystem::u8path(directory.filePath("projects.txt").toStdString());
    {
        const DataFileLock lock(path);
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, DataFileLock{path});
    }
    const DataFileLock lock(path);
}

QTEST_APPLESS_MAIN(ProjectModelTests)
#include "project_model_tests.moc"
