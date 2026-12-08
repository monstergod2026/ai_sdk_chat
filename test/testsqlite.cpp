#include <iostream>
#include <sqlite3.h>
#include <stdio.h>
using namespace std;

struct Student
{
    int id;
    std::string name;
    int age;
    int score;
    Student(int id = 0, const std::string& name = "", int age = 0, int score = 0)
        : id(id)
        , name(name)
        , age(age)
        , score(score)
    {
    }
};

class StudentDB
{
public:
    StudentDB(const std::string& db_name)
    {
        int rc = sqlite3_open(db_name.c_str(), &db);
        if (rc)
        {
            std::cerr << "Can't open database: " << sqlite3_errmsg(db) << std::endl;
            db = nullptr;
        }
        else
        {
            std::cout << "Opened database successfully" << std::endl;
        }
    }

    ~StudentDB()
    {
        if (db)
        {
            sqlite3_close(db);
        }
    }

    // 创建学生表
    bool createTable()
    {
        const char* sql = "CREATE TABLE IF NOT EXISTS students ("
                          "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                          "name TEXT NOT NULL,"
                          "age INTEGER NOT NULL,"
                          "score INTEGER NOT NULL);";
        char* errMsg = nullptr;
        int rc = sqlite3_exec(db, sql, nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK)
        {
            std::cerr << "SQL error: " << errMsg << std::endl;
            sqlite3_free(errMsg);
            return false;
        }
        return true;
    }
    // 插入学生记录
    bool insertStudent(const Student& student)
    {
        std::string sql = R"(INSERT INTO students (name, age, score) VALUES (?, ?, ?);)";
        sqlite3_stmt* stmt;
        int rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK)
        {
            std::cerr << "SQL error: " << sqlite3_errmsg(db) << std::endl;
            return false;
        }
        sqlite3_bind_text(stmt, 1, student.name.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 2, student.age);
        sqlite3_bind_int(stmt, 3, student.score);
        rc = sqlite3_step(stmt);
        if (rc != SQLITE_DONE)
        {
            std::cerr << "SQL error: " << sqlite3_errmsg(db) << std::endl;
            sqlite3_finalize(stmt);
            return false;
        }
        return true;
    }
    // 查询单个学生记录
    bool queryStudent(int id)
    {
        std::string sql = R"(SELECT * FROM students WHERE id = ?;)";
        sqlite3_stmt* stmt;
        int rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK)
        {
            std::cerr << "SQL error: " << sqlite3_errmsg(db) << std::endl;
            return false;
        }
        sqlite3_bind_int(stmt, 1, id);
        rc = sqlite3_step(stmt);
        if (rc == SQLITE_ROW)
        {
            std::cout << "ID: " << sqlite3_column_int(stmt, 0) << ", Name: " << sqlite3_column_text(stmt, 1)
                      << ", Age: " << sqlite3_column_int(stmt, 2) << ", Score: " << sqlite3_column_int(stmt, 3)
                      << std::endl;
        }
        else if (rc == SQLITE_DONE)
        {
            std::cout << "No student found with ID: " << id << std::endl;
        }
        else
        {
            std::cerr << "SQL error: " << sqlite3_errmsg(db) << std::endl;
            sqlite3_finalize(stmt);
            return false;
        }
        sqlite3_finalize(stmt);
        return true;
    }
    // 查询所有学生记录
    bool queryAllStudents()
    {
        const char* sql = "SELECT * FROM students;";
        sqlite3_stmt* stmt;
        int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
        if (rc != SQLITE_OK)
        {
            std::cerr << "SQL error: " << sqlite3_errmsg(db) << std::endl;
            return false;
        }
        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
        {
            std::cout << "ID: " << sqlite3_column_int(stmt, 0) << ", Name: " << sqlite3_column_text(stmt, 1)
                      << ", Age: " << sqlite3_column_int(stmt, 2) << ", Score: " << sqlite3_column_int(stmt, 3)
                      << std::endl;
        }
        sqlite3_finalize(stmt);
        return true;
    }
    // 删除学生记录
    bool deleteStudent(int id)
    {
        std::string sql = R"(DELETE FROM students WHERE id = ?;)";
        sqlite3_stmt* stmt;
        int rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK)
        {
            std::cerr << "SQL error: " << sqlite3_errmsg(db) << std::endl;
            return false;
        }
        sqlite3_bind_int(stmt, 1, id);
        rc = sqlite3_step(stmt);
        if (rc != SQLITE_DONE)
        {
            std::cerr << "SQL error: " << sqlite3_errmsg(db) << std::endl;
            sqlite3_finalize(stmt);
            return false;
        }
        sqlite3_finalize(stmt);
        return true;
    }
    // 更新学生记录
    bool updateStudent(int id, const Student& student)
    {
        std::string sql = R"(UPDATE students SET name = ?, age = ?, score = ? WHERE id = ?;)";
        sqlite3_stmt* stmt;
        int rc = sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK)
        {
            std::cerr << "SQL error: " << sqlite3_errmsg(db) << std::endl;
            return false;
        }
        sqlite3_bind_text(stmt, 1, student.name.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 2, student.age);
        sqlite3_bind_int(stmt, 3, student.score);
        sqlite3_bind_int(stmt, 4, id);
        rc = sqlite3_step(stmt);
        if (rc != SQLITE_DONE)
        {
            std::cerr << "SQL error: " << sqlite3_errmsg(db) << std::endl;
            sqlite3_finalize(stmt);
            return false;
        }
        sqlite3_finalize(stmt);
        return true;
    }

private:
    sqlite3* db;
};

int main()
{
    StudentDB db("students.db");
    if (!db.createTable())
    {
        return 1;
    }
    Student student1 = {1, "Alice", 20, 90};
    Student student2 = {2, "Bob", 22, 85};
    Student student3 = {3, "Charlie", 21, 88};
    db.insertStudent(student1);
    db.insertStudent(student2);
    db.insertStudent(student3);
    db.queryAllStudents();
    db.updateStudent(2, {2, "Bob", 23, 95});
    db.queryStudent(2);
    db.deleteStudent(1);
    
    db.queryAllStudents();
    return 0;
}