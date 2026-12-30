// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "scenario.h"

#include "ui/clipboard.h"
#include "ui/keys.h"
#include "ui/menu.h"
#include "ui/window.h"

#include <gtest/gtest.h>

using namespace cutefish::ui;

static std::string clipboardText()
{
    std::string text;
    Clipboard::requestText([&](std::string copied) { text = std::move(copied); });
    return text;
}

static void pasteText(TestDriver& driver, const std::string& text)
{
    Clipboard::setText(text);
    driver.chooseMenuItem("Edit", "Paste");
}

static KeyEvent shortcut(char letter, uint32_t keycode)
{
    KeyEvent event;
    event.key = key::letter(letter);
    event.keycode = keycode;
    event.modifiers = ControlModifier;
    return event;
}

TEST(MenuTest, MainMenu)
{
    Scenario scenario;
    const Menu* menu = scenario.driver.window().mainMenu();
    ASSERT_NE(menu, nullptr);
    EXPECT_EQ(menu->submenu(0)->role(), MenuRole::Application);
    ASSERT_NE(menu->submenu(1), nullptr);
    ASSERT_NE(menu->submenu(2), nullptr);
    EXPECT_EQ(menu->submenu(3)->role(), MenuRole::Windows);
}

TEST(MenuTest, ScientificMode)
{
    Scenario scenario;
    TestDriver& driver = scenario.driver;
    ASSERT_TRUE(driver.click("calculator:mode"));
    ASSERT_TRUE(driver.choosePopupItem("Scientific"));
    EXPECT_TRUE(driver.shows("key:sin"));
    driver.setKeyboardFocus(true);
    ASSERT_TRUE(driver.click("key:sin"));
    driver.typeText("30");
    driver.typeKey(key::Return);
    EXPECT_EQ(driver.text("expression"), "0.5");

    ASSERT_TRUE(driver.click("key:ANGLE"));
    EXPECT_EQ(driver.text("key:ANGLE"), "Rad");
    ASSERT_TRUE(driver.click("key:CLEAR"));
    pasteText(driver, "cos(pi)");
    driver.typeKey(key::Return);
    EXPECT_EQ(driver.text("expression"), "-1");

    ASSERT_TRUE(driver.click("key:CLEAR"));
    driver.typeText("(2+3)^2");
    driver.typeKey(key::Return);
    EXPECT_EQ(driver.text("expression"), "25");

    driver.typeKey('1', ControlModifier);
    EXPECT_FALSE(driver.shows("key:sin"));
    EXPECT_EQ(driver.text("expression"), "25");
    EXPECT_EQ(driver.findAll("history:entry").size(), 3u);
}

TEST(MenuTest, LiveConversionAndSwap)
{
    Scenario scenario;
    TestDriver& driver = scenario.driver;
    driver.setKeyboardFocus(true);
    driver.typeText("1500");
    ASSERT_TRUE(driver.chooseMenuItem("View", "Convert"));
    EXPECT_EQ(driver.text("conversion:input"), "1500");
    EXPECT_EQ(driver.text("conversion:result"), "1.5");
    EXPECT_LT(driver.frame("conversion:input").bottom(), driver.frame("conversion:result").y);
    EXPECT_DOUBLE_EQ(driver.frame("conversion:input").right(), driver.frame("conversion:result").right());
    driver.chooseMenuItem("Edit", "Copy");
    EXPECT_EQ(clipboardText(), "1.5");

    ASSERT_TRUE(driver.click("conversion:swap"));
    EXPECT_EQ(driver.text("conversion:input"), "1.5");
    EXPECT_EQ(driver.text("conversion:result"), "1500");

    ASSERT_TRUE(driver.click("conversion:category"));
    ASSERT_TRUE(driver.choosePopupItem("Speed"));
    driver.typeText("10");
    EXPECT_EQ(driver.text("conversion:result"), "18.52");
    ASSERT_TRUE(driver.click("conversion:to"));
    ASSERT_TRUE(driver.choosePopupItem("mph — Miles per hour"));
    EXPECT_EQ(driver.text("conversion:result"), "11.5077944802");

    driver.click("key:CLEAR");
    driver.typeText("1/0");
    EXPECT_EQ(driver.text("conversion:result"), "—");
    driver.typeKey(key::Return);
    EXPECT_EQ(driver.text("conversion:status"), "Cannot divide by zero");
    driver.typeKey(key::BackSpace);
    driver.typeText("2");
    EXPECT_FALSE(driver.shows("conversion:status"));
    EXPECT_EQ(driver.text("conversion:result"), "0.575389724012");

    driver.typeKey('1', ControlModifier);
    EXPECT_EQ(driver.text("expression"), "1500");
    driver.typeKey('3', ControlModifier);
    EXPECT_EQ(driver.text("conversion:result"), "0.575389724012");
}

TEST(MenuTest, CopyPasteAndClearHistory)
{
    Scenario scenario;
    TestDriver& driver = scenario.driver;
    for (const char* key : {"key:1", "key:2", "key:×", "key:3"})
        driver.click(key);
    driver.chooseMenuItem("Edit", "Copy");
    EXPECT_EQ(clipboardText(), "12×3");

    // Pasted text goes in as typed, skipping what the keypad does not have.
    driver.click("key:CLEAR");
    pasteText(driver, "1,234.5 + 10% =");
    EXPECT_EQ(driver.text("expression"), "1234.5+10%");
    pasteText(driver, "*2-1/4");
    EXPECT_EQ(driver.text("expression"), "1234.5+10%×2−1÷4");
    driver.click("key:CLEAR");
    pasteText(driver, "..5x+−3");
    EXPECT_EQ(driver.text("expression"), "0.5−3");

    // The same from the keyboard.
    driver.setKeyboardFocus(true);
    driver.pressKey(shortcut('c', 46));
    driver.releaseKey(shortcut('c', 46));
    EXPECT_EQ(clipboardText(), "0.5−3");
    driver.click("key:CLEAR");
    driver.pressKey(shortcut('v', 47));
    driver.releaseKey(shortcut('v', 47));
    EXPECT_EQ(driver.text("expression"), "0.5−3");

    driver.click("key:=");
    EXPECT_EQ(driver.findAll("history:entry").size(), 1u);
    driver.chooseMenuItem("Edit", "Clear History");
    EXPECT_EQ(driver.findAll("history:entry").size(), 0u);
    EXPECT_EQ(driver.text("expression"), "-2.5");
}
