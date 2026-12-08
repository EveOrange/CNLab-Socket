#include "common.h"
#include <sys/socket.h>
#include <cerrno>
bool send_all(int fd,const void* data,std::size_t n){
 auto p=static_cast<const char*>(data); while(n){auto k=send(fd,p,n,MSG_NOSIGNAL); if(k<0&&errno==EINTR)continue; if(k<=0)return false; p+=k;n-=k;}return true;
}
bool recv_exact(int fd,void* data,std::size_t n){
 auto p=static_cast<char*>(data);while(n){auto k=recv(fd,p,n,0);if(k<0&&errno==EINTR)continue;if(k<=0)return false;p+=k;n-=k;}return true;
}
bool send_line(int fd,const std::string& line){if(line.size()>4096||line.find('\n')!=std::string::npos||line.find('\r')!=std::string::npos)return false;auto s=line+'\n';return send_all(fd,s.data(),s.size());}
bool recv_line(int fd,std::string& line){line.clear();char c;while(recv_exact(fd,&c,1)){if(c=='\n')return true;if(c=='\r'||line.size()>=4096)return false;line+=c;}return false;}
