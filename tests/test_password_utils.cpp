#include <gtest/gtest.h>
#include <sodium.h>
#include "PasswordUtils.h"

class PasswordUtilsTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        ASSERT_GE(sodium_init(), 0);
    }
};

TEST_F(PasswordUtilsTest, HashPasswordReturnsNonEmptyHash) {
    std::string password = "MySecurePassword123";

    std::string hash = hashPassword(password);

    EXPECT_FALSE(hash.empty());
    EXPECT_NE(hash, password);
}

TEST_F(PasswordUtilsTest, CorrectPasswordVerifies) {
    std::string password = "MySecurePassword123";

    std::string hash = hashPassword(password);

    EXPECT_TRUE(verifyPassword(hash, password));
}

TEST_F(PasswordUtilsTest, IncorrectPasswordDoesNotVerify) {
    std::string password = "MySecurePassword123";

    std::string hash = hashPassword(password);

    EXPECT_FALSE(verifyPassword(hash, "WrongPassword123"));
}

TEST_F(PasswordUtilsTest, SamePasswordProducesDifferentHashes) {
    std::string password = "MySecurePassword123";

    std::string hash1 = hashPassword(password);
    std::string hash2 = hashPassword(password);

    // Each hash uses a randomly generated salt.
    EXPECT_NE(hash1, hash2);

    // Both hashes should still verify against the original password.
    EXPECT_TRUE(verifyPassword(hash1, password));
    EXPECT_TRUE(verifyPassword(hash2, password));
}

TEST_F(PasswordUtilsTest, InvalidHashDoesNotVerify) {
    std::string invalidHash = "this-is-not-a-valid-password-hash";

    EXPECT_FALSE(verifyPassword(invalidHash, "MySecurePassword123"));
}