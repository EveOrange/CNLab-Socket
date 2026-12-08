CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2
all: client server
client: src/client.cpp src/common.cpp src/common.h
	$(CXX) $(CXXFLAGS) src/client.cpp src/common.cpp -o client
server: src/server.cpp src/common.cpp src/common.h
	$(CXX) $(CXXFLAGS) src/server.cpp src/common.cpp -o server
clean:
	rm -f client server
.PHONY: all clean
