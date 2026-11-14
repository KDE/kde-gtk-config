# SPDX-FileCopyrightText: 2026 Alexander Berg <wehrwolfmann@gmail.com>
# SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

include(ECMAddTests)

ecm_add_test(fontdescriptiontest.cpp ${CMAKE_SOURCE_DIR}/kded/fontdescription.cpp
    TEST_NAME fontdescriptiontest
    LINK_LIBRARIES Qt::Gui Qt::Test PkgConfig::GTK+3
)
target_include_directories(fontdescriptiontest PRIVATE ${CMAKE_SOURCE_DIR}/kded)
