#include "project.hpp"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <exception>
#include <initializer_list>

namespace {
    using namespace coursework;

    QTableWidget* makeTable(const QStringList& headers, int stretchColumn, QWidget* parent) {
        auto* table = new QTableWidget(0, static_cast<int>(headers.size()), parent);
        table->setHorizontalHeaderLabels(headers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setAlternatingRowColors(true);
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionResizeMode(stretchColumn, QHeaderView::Stretch);
        return table;
    }

    void addRow(QTableWidget* table, std::initializer_list<QString> values) {
        const int row = table->rowCount();
        table->insertRow(row);
        int column = 0;
        for (const auto& value : values) {
            table->setItem(row, column++, new QTableWidgetItem(value));
        }
    }

    class ProjectWindow : public QMainWindow {
    public:
        explicit ProjectWindow(ProjectData& data) : data(data) {
            setWindowTitle("Управление проектами");
            resize(1060, 660);
            auto* splitter = new QSplitter(Qt::Horizontal, this);
            splitter->setChildrenCollapsible(false);
            setCentralWidget(splitter);

            auto* sidebar = new QWidget;
            splitter->addWidget(sidebar);
            sidebar->setMinimumWidth(220);
            auto* sidebarLayout = new QVBoxLayout(sidebar);
            sidebarLayout->addWidget(new QLabel("Проекты", sidebar));
            projectList = new QListWidget(sidebar);
            projectList->setTextElideMode(Qt::ElideRight);
            sidebarLayout->addWidget(projectList, 1);
            addButton(sidebarLayout, "Новый проект…", [this] { editProject(true); });
            addButton(sidebarLayout, "Студенты…", [this] { showStudents(); });

            auto* details = new QWidget;
            splitter->addWidget(details);
            auto* detailsLayout = new QVBoxLayout(details);
            heading = new QLabel(details);
            heading->setTextFormat(Qt::PlainText);
            heading->setWordWrap(true);
            auto headingFont = heading->font();
            headingFont.setPointSize(16);
            headingFont.setBold(true);
            heading->setFont(headingFont);
            detailsLayout->addWidget(heading);
            projectStatus = new QLabel(details);
            detailsLayout->addWidget(projectStatus);

            auto* projectActions = new QHBoxLayout;
            renameProjectButton = addButton(projectActions, "Переименовать…", [this] { editProject(false); });
            completeProjectButton = addButton(projectActions, "Завершить проект", [this] {
                auto* project = currentProject();
                change([&] { project->setCompleted(!project->isCompleted()); return true; });
            });
            projectActions->addStretch();
            deleteProjectButton = addButton(projectActions, "Удалить проект…", [this] { deleteProject(); });
            detailsLayout->addLayout(projectActions);

            tabs = new QTabWidget(details);
            detailsLayout->addWidget(tabs, 1);
            setupTasks();
            setupResults();
            setupMembers();
            splitter->setStretchFactor(1, 1);
            splitter->setSizes({235, 825});

            connect(projectList, &QListWidget::currentRowChanged, this, [this] { refreshDetails(false); });
            refreshProjects(0, false);
        }

    private:
        ProjectData& data;
        QListWidget* projectList;
        QLabel* heading;
        QLabel* projectStatus;
        QTabWidget* tabs;
        QTableWidget* taskTable;
        QTableWidget* resultTable;
        QTableWidget* memberTable;
        QPushButton* renameProjectButton;
        QPushButton* completeProjectButton;
        QPushButton* deleteProjectButton;
        QPushButton* editTaskButton;
        QPushButton* toggleTaskButton;
        QPushButton* assignTaskButton;
        QPushButton* deleteTaskButton;
        QPushButton* editResultButton;
        QPushButton* deleteResultButton;
        QPushButton* removeMemberButton;

        template <class Action>
        QPushButton* addButton(QBoxLayout* layout, const QString& text, Action action) {
            auto* button = new QPushButton(text);
            layout->addWidget(button);
            connect(button, &QPushButton::clicked, this, action);
            return button;
        }

        void setupTasks() {
            auto* page = new QWidget(tabs);
            auto* layout = new QVBoxLayout(page);
            taskTable = makeTable({"Задача", "Статус", "Ответственный", "Описание"}, 3, page);
            taskTable->setColumnWidth(0, 170);
            taskTable->setColumnWidth(1, 95);
            taskTable->setColumnWidth(2, 135);
            layout->addWidget(taskTable);
            auto* actions = new QHBoxLayout;
            addButton(actions, "Добавить…", [this] { editEntry(true, true); });
            editTaskButton = addButton(actions, "Изменить…", [this] { editEntry(true, false); });
            toggleTaskButton = addButton(actions, "Выполнить", [this] { toggleTask(); });
            assignTaskButton = addButton(actions, "Назначить…", [this] { assignTask(); });
            actions->addStretch();
            deleteTaskButton = addButton(actions, "Удалить…", [this] { deleteEntry(true); });
            layout->addLayout(actions);
            tabs->addTab(page, "Задачи");
            connect(taskTable, &QTableWidget::itemSelectionChanged, this, [this] { updateActions(); });
            connect(taskTable, &QTableWidget::currentCellChanged, this, [this] { updateActions(); });
        }

        void setupResults() {
            auto* page = new QWidget(tabs);
            auto* layout = new QVBoxLayout(page);
            resultTable = makeTable({"Результат", "Описание"}, 1, page);
            resultTable->setColumnWidth(0, 215);
            layout->addWidget(resultTable);
            auto* actions = new QHBoxLayout;
            addButton(actions, "Добавить…", [this] { editEntry(false, true); });
            editResultButton = addButton(actions, "Изменить…", [this] { editEntry(false, false); });
            actions->addStretch();
            deleteResultButton = addButton(actions, "Удалить…", [this] { deleteEntry(false); });
            layout->addLayout(actions);
            tabs->addTab(page, "Результаты");
            connect(resultTable, &QTableWidget::itemSelectionChanged, this, [this] { updateActions(); });
            connect(resultTable, &QTableWidget::currentCellChanged, this, [this] { updateActions(); });
        }

        void setupMembers() {
            auto* page = new QWidget(tabs);
            auto* layout = new QVBoxLayout(page);
            memberTable = makeTable({"ID", "Студент"}, 1, page);
            memberTable->setColumnWidth(0, 80);
            layout->addWidget(memberTable);
            auto* actions = new QHBoxLayout;
            addButton(actions, "Добавить участника…", [this] { addMember(); });
            actions->addStretch();
            removeMemberButton = addButton(actions, "Удалить из проекта…", [this] { removeMember(); });
            layout->addLayout(actions);
            tabs->addTab(page, "Участники");
            connect(memberTable, &QTableWidget::itemSelectionChanged, this, [this] { updateActions(); });
            connect(memberTable, &QTableWidget::currentCellChanged, this, [this] { updateActions(); });
        }

        int currentProjectId() const {
            const auto* item = projectList->currentItem();
            return item ? item->data(Qt::UserRole).toInt() : 0;
        }

        Project* currentProject() const {
            const int id = currentProjectId();
            const auto project = std::find_if(data.projects.begin(), data.projects.end(), [id](const Project& entry) {
                return entry.getId() == id;
            });
            return project == data.projects.end() ? nullptr : &*project;
        }

        void refreshProjects(int selectedId, bool keepRows) {
            const QSignalBlocker blocker(projectList);
            projectList->clear();
            for (const Project& project : data.projects) {
                auto* item = new QListWidgetItem(QString::fromStdString(project.getTitle()), projectList);
                item->setData(Qt::UserRole, project.getId());
                if (project.getId() == selectedId) {
                    projectList->setCurrentItem(item);
                }
            }
            if (!projectList->currentItem() && projectList->count() > 0) {
                projectList->setCurrentRow(0);
            }
            refreshDetails(keepRows && selectedId == currentProjectId());
        }

        void refreshDetails(bool keepRows) {
            const auto* project = currentProject();
            heading->setText(project ? QString::fromStdString(project->getTitle()) : "Создайте первый проект");
            projectStatus->setText(project
                ? QString("ID %1 · %2").arg(project->getId()).arg(project->isCompleted() ? "Завершён" : "Открыт")
                : QString());
            projectStatus->setVisible(project != nullptr);
            renameProjectButton->setEnabled(project != nullptr);
            completeProjectButton->setEnabled(project != nullptr);
            deleteProjectButton->setEnabled(project != nullptr);
            completeProjectButton->setText(project && project->isCompleted() ? "Открыть снова" : "Завершить проект");
            tabs->setEnabled(project != nullptr);

            const int taskRow = taskTable->currentRow();
            const int resultRow = resultTable->currentRow();
            const int memberRow = memberTable->currentRow();
            const QSignalBlocker taskBlocker(taskTable);
            const QSignalBlocker resultBlocker(resultTable);
            const QSignalBlocker memberBlocker(memberTable);
            taskTable->setRowCount(0);
            resultTable->setRowCount(0);
            memberTable->setRowCount(0);
            if (project) {
                for (const auto& task : project->getTasks()) {
                    const auto* student = data.findStudent(task.assigneeId);
                    addRow(taskTable, {QString::fromStdString(task.title), task.done ? "Готово" : "Открыта",
                                       student ? QString::fromStdString(student->name) : "—",
                                       QString::fromStdString(task.description)});
                }
                for (const auto& result : project->getResults()) {
                    addRow(resultTable, {QString::fromStdString(result.title), QString::fromStdString(result.description)});
                }
                for (const auto& [id, name] : project->getMembers()) {
                    addRow(memberTable, {QString::number(id), QString::fromStdString(name)});
                }
                if (keepRows) {
                    restoreRow(taskTable, taskRow);
                    restoreRow(resultTable, resultRow);
                    restoreRow(memberTable, memberRow);
                }
            }
            updateActions();
        }

        static void restoreRow(QTableWidget* table, int row) {
            if (row >= 0 && table->rowCount() > 0) {
                table->selectRow(std::min(row, table->rowCount() - 1));
            }
        }

        static bool hasSelectedRow(const QTableWidget* table) {
            const int row = table->currentRow();
            const auto* item = row >= 0 ? table->item(row, 0) : nullptr;
            return item && item->isSelected();
        }

        void updateActions() {
            const auto* project = currentProject();
            const int taskRow = taskTable->currentRow();
            const bool taskSelected = project && hasSelectedRow(taskTable);
            const bool resultSelected = project && hasSelectedRow(resultTable);
            const bool memberSelected = project && hasSelectedRow(memberTable);
            editTaskButton->setEnabled(taskSelected);
            toggleTaskButton->setEnabled(taskSelected);
            toggleTaskButton->setText(taskSelected && project->getTasks()[taskRow].done ? "Открыть снова" : "Выполнить");
            assignTaskButton->setEnabled(taskSelected);
            deleteTaskButton->setEnabled(taskSelected);
            editResultButton->setEnabled(resultSelected);
            deleteResultButton->setEnabled(resultSelected);
            removeMemberButton->setEnabled(memberSelected);
        }

        template <class Action>
        bool change(Action action) {
            ProjectData before = data;
            const int previousId = currentProjectId();
            try {
                if (!action()) {
                    return false;
                }
                data.save(dataFile);
            } catch (const std::exception& error) {
                data.students.swap(before.students);
                data.projects.swap(before.projects);
                refreshProjects(previousId, true);
                auto* parent = QApplication::activeModalWidget();
                QMessageBox::critical(parent ? parent : this, "Не удалось сохранить изменение",
                                      QString::fromUtf8(error.what()));
                return false;
            }
            refreshProjects(previousId, true);
            statusBar()->showMessage("Изменения сохранены", 2500);
            return true;
        }

        void editProject(bool creating) {
            const QString title = creating ? "Новый проект" : "Переименование проекта";
            QString value = creating ? QString() : QString::fromStdString(currentProject()->getTitle());
            while (true) {
                bool accepted;
                value = QInputDialog::getText(this, title, "Название", QLineEdit::Normal, value, &accepted).trimmed();
                if (!accepted) {
                    return;
                }
                const std::string name = value.toStdString();
                const auto* project = currentProject();
                if (value.isEmpty() || (data.hasProjectTitle(name) && (creating || project->getTitle() != name))) {
                    QMessageBox::warning(this, title, value.isEmpty() ? "Введите название проекта."
                                                                      : "Проект с таким названием уже есть.");
                    continue;
                }
                if (creating) {
                    if (change([&] { data.projects.emplace_back(name); return true; })) {
                        refreshProjects(data.projects.back().getId(), false);
                    }
                } else {
                    change([&] { currentProject()->rename(name); return true; });
                }
                return;
            }
        }

        bool confirmDelete(const QString& prompt) {
            return QMessageBox::question(this, "Подтверждение", prompt, QMessageBox::Yes | QMessageBox::No,
                                         QMessageBox::No) == QMessageBox::Yes;
        }

        void deleteProject() {
            const auto* project = currentProject();
            if (!confirmDelete("Удалить проект вместе с его задачами и результатами?")) {
                return;
            }
            change([&] {
                data.projects.remove_if([project](const Project& entry) { return &entry == project; });
                return true;
            });
        }

        void showStudents() {
            QDialog dialog(this);
            dialog.setWindowTitle("Студенты");
            dialog.resize(390, 350);
            auto* layout = new QVBoxLayout(&dialog);
            auto* list = new QListWidget(&dialog);
            layout->addWidget(list, 1);
            const auto fill = [&] {
                list->clear();
                for (const auto& student : data.students) {
                    list->addItem(QString("%1. %2").arg(student.id).arg(QString::fromStdString(student.name)));
                }
            };
            fill();
            auto* actions = new QHBoxLayout;
            addButton(actions, "Добавить студента…", [&] {
                bool accepted;
                const QString name = QInputDialog::getText(&dialog, "Новый студент", "Имя", QLineEdit::Normal,
                                                          QString(), &accepted).trimmed();
                if (!accepted) {
                    return;
                }
                if (name.isEmpty()) {
                    QMessageBox::warning(&dialog, "Новый студент", "Введите имя студента.");
                    return;
                }
                if (change([&] { data.students.emplace_back(name.toStdString()); return true; })) {
                    fill();
                }
            });
            actions->addStretch();
            addButton(actions, "Закрыть", [&] { dialog.accept(); });
            layout->addLayout(actions);
            dialog.exec();
        }

        void editEntry(bool isTask, bool creating) {
            auto* project = currentProject();
            const int row = isTask ? taskTable->currentRow() : resultTable->currentRow();
            std::string oldTitle;
            std::string oldDescription;
            if (!creating) {
                oldTitle = isTask ? project->getTasks()[row].title : project->getResults()[row].title;
                oldDescription = isTask ? project->getTasks()[row].description : project->getResults()[row].description;
            }

            QDialog dialog(this);
            dialog.setWindowTitle(isTask ? "Задача" : "Результат");
            dialog.resize(480, 250);
            auto* form = new QFormLayout(&dialog);
            auto* title = new QLineEdit(QString::fromStdString(oldTitle), &dialog);
            auto* description = new QPlainTextEdit(QString::fromStdString(oldDescription), &dialog);
            form->addRow("Название", title);
            form->addRow("Описание", description);
            auto* buttons = new QDialogButtonBox(&dialog);
            auto* save = buttons->addButton("Сохранить", QDialogButtonBox::AcceptRole);
            buttons->addButton("Отмена", QDialogButtonBox::RejectRole);
            form->addRow(buttons);
            connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
            connect(save, &QPushButton::clicked, &dialog, [&] {
                const QString newTitle = title->text().trimmed();
                if (newTitle.isEmpty()) {
                    QMessageBox::warning(&dialog, dialog.windowTitle(), "Введите название.");
                    return;
                }
                const auto name = newTitle.toStdString();
                const auto text = description->toPlainText().toStdString();
                bool duplicate = false;
                const bool saved = change([&] {
                    auto* selected = currentProject();
                    if (creating) {
                        duplicate = !(isTask ? selected->addTask(name, text) : selected->addResult(name, text));
                        return !duplicate;
                    }
                    const auto result = isTask ? selected->editTask(oldTitle, name, text)
                                               : selected->editResult(oldTitle, name, text);
                    duplicate = result == EditResult::duplicateTitle;
                    return result == EditResult::updated;
                });
                if (saved) {
                    dialog.accept();
                } else if (duplicate) {
                    QMessageBox::warning(&dialog, dialog.windowTitle(), "Запись с таким названием уже есть.");
                }
            });
            dialog.exec();
        }

        void deleteEntry(bool isTask) {
            auto* project = currentProject();
            const int row = isTask ? taskTable->currentRow() : resultTable->currentRow();
            const std::string title = isTask ? project->getTasks()[row].title : project->getResults()[row].title;
            if (confirmDelete(isTask ? "Удалить выбранную задачу?" : "Удалить выбранный результат?")) {
                change([&] { return isTask ? project->deleteTask(title) : project->deleteResult(title); });
            }
        }

        void toggleTask() {
            auto* project = currentProject();
            const auto& task = project->getTasks()[taskTable->currentRow()];
            change([&] { return task.done ? project->taskundone(task.title) : project->taskdone(task.title); });
        }

        int pickStudent(const QString& title, const QString& label, const std::vector<std::pair<int, std::string>>& students,
                        int current = -1) {
            QDialog dialog(this);
            dialog.setWindowTitle(title);
            auto* form = new QFormLayout(&dialog);
            auto* list = new QComboBox(&dialog);
            if (current >= 0) {
                list->addItem("Без ответственного", 0);
            }
            for (const auto& [id, name] : students) {
                list->addItem(QString("%1. %2").arg(id).arg(QString::fromStdString(name)), id);
            }
            if (current >= 0) {
                list->setCurrentIndex(list->findData(current));
            }
            form->addRow(label, list);
            auto* buttons = new QDialogButtonBox(&dialog);
            buttons->addButton("Подтвердить", QDialogButtonBox::AcceptRole);
            buttons->addButton("Отмена", QDialogButtonBox::RejectRole);
            connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
            connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
            form->addRow(buttons);
            return dialog.exec() == QDialog::Accepted ? list->currentData().toInt() : -1;
        }

        void assignTask() {
            auto* project = currentProject();
            const auto& task = project->getTasks()[taskTable->currentRow()];
            const int id = pickStudent("Ответственный за задачу", "Участник", project->getMembers(), task.assigneeId);
            if (id >= 0) {
                change([&] { return project->assignTask(task.title, id) == AssignmentResult::updated; });
            }
        }

        void addMember() {
            auto* project = currentProject();
            const auto& members = project->getMembers();
            std::vector<std::pair<int, std::string>> available;
            for (const auto& student : data.students) {
                if (std::none_of(members.begin(), members.end(), [&](const auto& member) { return member.first == student.id; })) {
                    available.emplace_back(student.id, student.name);
                }
            }
            if (available.empty()) {
                QMessageBox::information(this, "Участники", data.students.empty()
                    ? "Сначала добавьте студента в разделе «Студенты»." : "Все студенты уже участвуют в этом проекте.");
                return;
            }
            const int id = pickStudent("Добавление участника", "Студент", available);
            if (id > 0) {
                change([&] { return project->addMember(*data.findStudent(id)); });
            }
        }

        void removeMember() {
            auto* project = currentProject();
            const int id = project->getMembers()[memberTable->currentRow()].first;
            if (confirmDelete("Удалить участника из проекта и снять его назначения?")) {
                change([&] { return project->deleteMember(*data.findStudent(id)); });
            }
        }
    };
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    try {
        const DataFileLock lock(dataFile);
        ProjectData data;
        data.load(dataFile);
        ProjectWindow window(data);
        window.show();
        return app.exec();
    } catch (const std::exception& error) {
        QMessageBox::critical(nullptr, "Не удалось открыть приложение", QString::fromUtf8(error.what()));
        return 1;
    }
}
