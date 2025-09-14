#include "mysql.h"
#include <iostream>
#include <cassert>

void testConnect(mg::Mysql &sql)
{
    std::cout << "Testing connection..." << std::endl;
    if (!sql.connect("mogaitesheng", "277736", "test", "localhost", 3306))
    {
        std::cerr << "Connection failed!" << std::endl;
        assert(false && "connect failed");
    }
    std::cout << "Connection successful!" << std::endl;
}

void testCreateTable(mg::Mysql &sql)
{
    std::cout << "Testing table creation..." << std::endl;

    if (!sql.execute("DROP TABLE IF EXISTS products"))
    {
        std::cerr << "Failed to drop table!" << std::endl;
        assert(false && "drop table failed");
    }

    std::string createTableSql = R"(
        CREATE TABLE IF NOT EXISTS `products` (
            `id` INT AUTO_INCREMENT PRIMARY KEY,
            `name` VARCHAR(255) NOT NULL,
            `product_no` VARCHAR(50) UNIQUE NOT NULL,
            `price` DECIMAL(10, 2) NOT NULL,
            `description` TEXT,
            `created_at` TIMESTAMP DEFAULT CURRENT_TIMESTAMP
        )
    )";

    if (!sql.execute(createTableSql))
    {
        std::cerr << "Failed to create table!" << std::endl;
        assert(false && "create table failed");
    }
    std::cout << "Table creation successful!" << std::endl;
}

void testInsert(mg::Mysql &sql)
{
    std::cout << "Testing insert operation..." << std::endl;

    // Insert first product
    std::string insertSql = "INSERT INTO `products` (`name`, `product_no`, `price`, `description`) VALUES (?, ?, ?, ?)";
    std::string name1 = "Test Product 1";
    std::string productNo1 = "TP001";
    double price1 = 99.99;
    std::string desc1 = "This is a test product";

    auto params1 = std::make_tuple(std::ref(name1), std::ref(productNo1), std::ref(price1), std::ref(desc1));
    if (!sql.execute(insertSql, params1))
    {
        std::cerr << "Failed to insert first product!" << std::endl;
        assert(false && "insert failed");
    }

    // Insert second product
    std::string name2 = "Test Product 2";
    std::string productNo2 = "TP002";
    double price2 = 199.99;
    std::string desc2 = "This is another test product";

    auto params2 = std::make_tuple(std::ref(name2), std::ref(productNo2), std::ref(price2), std::ref(desc2));
    if (!sql.execute(insertSql, params2))
    {
        std::cerr << "Failed to insert second product!" << std::endl;
        assert(false && "insert failed");
    }

    std::string name3 = "Test Product 3 and much";
    std::string productNo3 = "TP003";
    double price3 = 666.666;
    std::string desc3 = "This is another test product6";
    auto params3 = std::make_tuple(std::ref(name3), std::ref(productNo3), std::ref(price3), std::ref(desc3));
    if (!sql.execute(insertSql, params3))
    {
        std::cerr << "Failed to insert third product!" << std::endl;
        assert(false && "insert failed");
    }

    std::cout << "Insert operations successful!" << std::endl;
}

void testSelect(mg::Mysql &sql)
{
    std::cout << "Testing select operation..." << std::endl;

    // Select all products
    std::string selectSql = "SELECT * FROM `products`";
    if (!sql.execute(selectSql))
    {
        std::cerr << "Failed to select products!" << std::endl;
        assert(false && "select failed");
    }

    std::cout << "All products:" << std::endl;
    while (sql.next())
    {
        int id = sql.getData("id");
        std::string name = sql.getData("name");
        std::string product_no = sql.getData("product_no");
        std::string price = sql.getData("price");
        std::string description = sql.getData("description");

        std::cout << "ID: " << id
                  << ", Name: " << name
                  << ", Product No: " << product_no
                  << ", Price: " << price
                  << ", Description: " << description << std::endl;
    }

    // Select specific product by ID
    std::string selectByIdSql = "SELECT * FROM `products` WHERE `id` = ?";
    int id = 1;
    auto params = std::make_tuple(std::ref(id));
    if (!sql.execute(selectByIdSql, params))
    {
        std::cerr << "Failed to select product by ID!" << std::endl;
        assert(false && "select by ID failed");
    }

    if (sql.next())
    {
        int productId = sql.getData("id");
        std::string name = sql.getData("name");
        std::string product_no = sql.getData("product_no");
        std::string price = sql.getData("price");
        std::string description = sql.getData("description");

        std::cout << "Selected product by ID:" << std::endl;
        std::cout << "ID: " << productId
                  << ", Name: " << name
                  << ", Product No: " << product_no
                  << ", Price: " << price
                  << ", Description: " << description << std::endl;
    }

    std::cout << "Select operations successful!" << std::endl;
}

void testUpdate(mg::Mysql &sql)
{
    std::cout << "Testing update operation..." << std::endl;

    std::string updateSql = "UPDATE `products` SET `name` = ?, `price` = ? WHERE `id` = ?";
    std::string newName = "Updated Product 1";
    double newPrice = 149.99;
    int id = 1;

    auto params = std::make_tuple(std::ref(newName), std::ref(newPrice), std::ref(id));
    if (!sql.execute(updateSql, params))
    {
        std::cerr << "Failed to update product!" << std::endl;
        assert(false && "update failed");
    }

    std::cout << "Update operation successful!" << std::endl;
}

void testDelete(mg::Mysql &sql)
{
    std::cout << "Testing delete operation..." << std::endl;

    std::string deleteSql = "DELETE FROM `products` WHERE `id` = ?";
    int id = 2;

    auto params = std::make_tuple(std::ref(id));
    if (!sql.execute(deleteSql, params))
    {
        std::cerr << "Failed to delete product!" << std::endl;
        assert(false && "delete failed");
    }

    std::cout << "Delete operation successful!" << std::endl;
}

void testTransaction(mg::Mysql &sql)
{
    std::cout << "Testing transaction..." << std::endl;

    // Start transaction
    if (!sql.transaction())
    {
        std::cerr << "Failed to start transaction!" << std::endl;
        assert(false && "transaction start failed");
    }

    // Insert product in transaction
    std::string insertSql = "INSERT INTO `products` (`name`, `product_no`, `price`, `description`) VALUES (?, ?, ?, ?)";
    std::string name = "Transaction Product";
    std::string productNo = "TP004";
    double price = 299.99;
    std::string desc = "This product is inserted in a transaction";

    auto params = std::make_tuple(std::ref(name), std::ref(productNo), std::ref(price), std::ref(desc));
    if (!sql.execute(insertSql, params))
    {
        std::cerr << "Failed to insert product in transaction!" << std::endl;
        sql.rollback();
        assert(false && "transaction insert failed");
    }

    // Commit transaction
    if (!sql.commit())
    {
        std::cerr << "Failed to commit transaction!" << std::endl;
        assert(false && "transaction commit failed");
    }

    std::cout << "Transaction test successful!" << std::endl;
}

int main()
{
    mg::Mysql sql;

    try
    {
        testConnect(sql);
        testCreateTable(sql);
        testInsert(sql);
        testSelect(sql);
        testUpdate(sql);
        testSelect(sql); // Select again to verify update
        testDelete(sql);
        testSelect(sql); // Select again to verify delete
        testTransaction(sql);
        testSelect(sql); // Select again to verify transaction
        std::cout << "All tests passed!" << std::endl;
    }
    catch (const std::exception &e)
    {
        std::cerr << "Exception occurred: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}