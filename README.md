# Whitelisted-Shell-Commands-Via-Socket
A service which executes only whitelisted commands sent via a TCP socket.

Put the commands in tcpwhitelist.txt one command per line and start the service from the same directory as the user you need to execute the commands. Make sure tcpwhitelist.txt is readable by that user.

WARNING: Make sure only 'safe' commands are put in tcpwhitelist.txt otherwise this service is a significant security risk! Make an executable .sh file for specifically formatted unsafe commands and add that filename to the whilelist rather than the generic unsafe commands themselves. Audit the code yourself before using for anything serious.

e.g.

echo 'pwd' >tcpwhitelist.txt

echo 'ls' >>tcpwhitelist.txt

sudo echo

sudo -u username qwen3827btcpwhitelist2.bin &

echo 'pwd' | nc 127.0.0.1 8181

echo 'ls' | nc 127.0.0.1 8181

echo 'whoami' | nc 127.0.0.1 8181
