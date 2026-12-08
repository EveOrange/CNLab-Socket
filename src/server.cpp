#include "common.h"
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>
int main(){
 int s=socket(AF_INET,SOCK_STREAM,0);if(s<0){perror("socket");return 1;}
 int yes=1;setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
 sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(9000);a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
 if(bind(s,reinterpret_cast<sockaddr*>(&a),sizeof a)<0||listen(s,5)<0){perror("bind/listen");close(s);return 1;}
 std::cout<<"Listening on 127.0.0.1:9000"<<std::endl;
 while(true){int c=accept(s,nullptr,nullptr);if(c<0){perror("accept");break;}std::string line;
 while(recv_line(c,line)){if(line=="QUIT"){send_line(c,"OK");break;}if(!send_line(c,line=="PING"?"OK PONG":"ERR not implemented"))break; /* TODO A: dispatch file commands */}
 close(c);}close(s);return 0;
}
