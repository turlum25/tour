/* SPDX-License-Identifier: MIT */
#ifndef TOUR_CURL_H
#define TOUR_CURL_H
#define TOUR_CURL_PREVIEW_BODY 0
#define TOUR_CURL_COUNT_BODY 1
#define TOUR_CURL_DISCORD 2
int tour_curl_transfer(const char *url,const char *post,int mode);
void tour_fetch(const char *url);
#endif
