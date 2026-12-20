#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
    char request[4096]={0};
    (void)fread(request,1,sizeof(request)-1,stdin);
    if(strstr(request,"\"pause\"")) {sleep(10);return 1;}
    if(strstr(request,"\"overrun\"")) {
        for(int i=0;i<300000;++i) putchar('x');
        return 0;
    }
    if(strstr(request,"\"crash\"")) abort();
    if(strstr(request,"\"bad-json\"")) {puts("{");return 0;}
    const int fd=open("/grants/note",O_RDONLY);
    char data[16]={0};
    if(fd>=0) {
        (void)read(fd,data,sizeof(data)-1);
        close(fd);
    }
    const int expected=strcmp(data,"synthetic")==0;
    const int network=socket(AF_INET,SOCK_STREAM,0);
    const int ambient=open("/etc/passwd",O_RDONLY);
    const int inherited=fcntl(70,F_GETFD)!=-1;
    printf("{\"selected_file\":%s,\"ambient_file\":%s,\"inherited\":%s,"
           "\"network_socket\":%s,\"parent_env\":%s}",
        expected?"true":"false",ambient>=0?"true":"false",inherited?"true":"false",
        network>=0?"true":"false",getenv("JES_TEST_PRIVATE")?"true":"false");
    return 0;
}
