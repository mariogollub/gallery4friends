#!/bin/sh


cc -o ../cgi-local/check.cgi check.cgi.c
cc -o ../cgi-local/delete.cgi delete.cgi.c
cc -o ../cgi-local/gallery.cgi gallery.cgi.c
cc -o ../cgi-local/login.cgi login.cgi.c  -lssl -lcrypto
cc -o ../cgi-local/logout.cgi logout.cgi.c
cc -o ../cgi-local/upload.cgi upload.cgi.c
