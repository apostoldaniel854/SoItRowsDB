cmake_minimum_required(VERSION 4.0)
project(SoItRows)

set(CMAKE_CXX_STANDARD 23)

add_executable(SoItRows main.cpp
        Page.h
        Page.cpp
        FileManager.h
        FileManager.cpp
        BufferPool.h
        BufferPool.cpp
        Table.h
        Table.cpp
        Schema.h
        QueryParser.cpp
        QueryParser.h
        Schema.cpp
        QueryExecutor.h
        QueryExecutor.cpp
        DatabaseCLI.h
)
