#include "common.h"
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>
int main(){int s=socket(AF_INET,SOCK_STREAM,0);if(s<0){perror("socket");return 1;}sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(9000);inet_pton(AF_INET,"127.0.0.1",&a.sin_addr);
 if(connect(s,reinterpret_cast<sockaddr*>(&a),sizeof a)<0){perror("connect");close(s);return 1;}
 std::string line,reply;while(std::cout<<"> "&&std::getline(std::cin,line)){if(!send_line(s,line)||!recv_line(s,reply)){std::cerr<<"Connection closed\n";break;}std::cout<<reply<<'\n';if(line=="QUIT")break; /* TODO B: parse commands and handle payloads */}close(s);return 0;}
