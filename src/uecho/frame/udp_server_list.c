/******************************************************************
 *
 * uEcho for C
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#include <uecho/frame/server.h>
#include <uecho/net/interface.h>

/****************************************
 * uecho_udp_serverlist_new
 ****************************************/

uEchoUdpServerList* uecho_udp_serverlist_new(void)
{
  uEchoUdpServerList* servers;

  servers = (uEchoUdpServerList*)malloc(sizeof(uEchoUdpServerList));
  if (!servers)
    return NULL;

  uecho_list_header_init((uEchoList*)servers);

  return servers;
}

/****************************************
 * uecho_udp_serverlist_delete
 ****************************************/

void uecho_udp_serverlist_delete(uEchoUdpServerList* servers)
{
  uecho_udp_serverlist_close(servers);
  uecho_udp_serverlist_stop(servers);
  uecho_udp_serverlist_clear(servers);

  free(servers);
}

/****************************************
 * uecho_udp_serverlist_open
 ****************************************/

bool uecho_udp_serverlist_open(uEchoUdpServerList* servers)
{
  uEchoUdpServer* server;
  uEchoNetworkInterfaceList* netIfList;
  uEchoNetworkInterface* netIf;
  bool allActionsSucceeded;

  uecho_udp_serverlist_close(servers);

  netIfList = uecho_net_interfacelist_new();

  if (uecho_net_gethostinterfaces(netIfList) <= 0) {
    uecho_net_interfacelist_delete(netIfList);
    return false;
  }

  allActionsSucceeded = true;

  for (netIf = uecho_net_interfacelist_gets(netIfList); netIf; netIf = uecho_net_interface_next(netIf)) {
    server = uecho_udp_server_new();
    if (!server) {
      allActionsSucceeded = false;
      break;
    }

    if (!uecho_udp_server_open(server, uecho_net_interface_getaddress(netIf))) {
      allActionsSucceeded = false;
      uecho_udp_server_delete(server);
      break;
    }

    uecho_udp_serverlist_add(servers, server);
  }

  uecho_net_interfacelist_delete(netIfList);

  if (!allActionsSucceeded) {
    uecho_udp_serverlist_close(servers);
    return false;
  }

  return true;
}

/****************************************
 * uecho_udp_serverlist_close
 ****************************************/

bool uecho_udp_serverlist_close(uEchoUdpServerList* servers)
{
  uEchoUdpServer* server;
  bool allActionsSucceeded;

  allActionsSucceeded = true;
  for (server = uecho_udp_serverlist_gets(servers); server; server = uecho_udp_server_next(server)) {
    allActionsSucceeded &= uecho_udp_server_close(server);
  }

  return allActionsSucceeded;
}

/****************************************
 * uecho_udp_serverlist_start
 ****************************************/

bool uecho_udp_serverlist_start(uEchoUdpServerList* servers)
{
  uEchoUdpServer* server;
  bool allActionsSucceeded;

  uecho_udp_serverlist_stop(servers);

  allActionsSucceeded = true;
  for (server = uecho_udp_serverlist_gets(servers); server; server = uecho_udp_server_next(server)) {
    allActionsSucceeded &= uecho_udp_server_start(server);
  }

  return allActionsSucceeded;
}

/****************************************
 * uecho_udp_serverlist_stop
 ****************************************/

bool uecho_udp_serverlist_stop(uEchoUdpServerList* servers)
{
  uEchoUdpServer* server;
  bool allActionsSucceeded;

  allActionsSucceeded = true;
  for (server = uecho_udp_serverlist_gets(servers); server; server = uecho_udp_server_next(server)) {
    allActionsSucceeded &= uecho_udp_server_stop(server);
  }

  return allActionsSucceeded;
}

/****************************************
 * uecho_udp_serverlist_isrunning
 ****************************************/

bool uecho_udp_serverlist_isrunning(uEchoUdpServerList* servers)
{
  return (0 < uecho_udp_serverlist_size(servers)) ? true : false;
}

/****************************************
 * uecho_udp_serverlist_isboundaddress
 ****************************************/

bool uecho_udp_serverlist_isboundaddress(uEchoUdpServerList* servers, const char* addr)
{
  uEchoUdpServer* server;
  uEchoSocket* sock;

  for (server = uecho_udp_serverlist_gets(servers); server; server = uecho_udp_server_next(server)) {
    sock = uecho_udp_getsocket(server);
    if (!sock)
      continue;
    if (uecho_socket_isboundaddress(sock, addr))
      return true;
  }

  return false;
}

/****************************************
 * uecho_udp_serverlist_sendto
 ****************************************/

bool uecho_udp_serverlist_sendto(uEchoUdpServerList* servers, const char* addr, byte* msg, size_t msgLen, bool* requireBoundRoute)
{
  *requireBoundRoute = false;
  uEchoUdpServer* first = uecho_udp_serverlist_gets(servers);
  if (!first)
    return false;

  char local[UECHO_NET_IPV4_ADDRSTRING_MAXSIZE];
  bool found = uecho_socket_getipv4routesource(addr, uEchoUdpPort, local, sizeof(local), requireBoundRoute);
  // An IPv4 peer of a running controller must use its route's bound UDP 3610
  // socket, or replies may be sent to the wrong interface/port.
  if (*requireBoundRoute && !found)
    return false;

  for (uEchoUdpServer* server = first; server; server = uecho_udp_server_next(server)) {
    uEchoSocket* sock = uecho_udp_getsocket(server);
    if (!sock || !uecho_socket_isbound(sock) || (found && !uecho_socket_isboundaddress(sock, local)))
      continue;
    return msgLen == uecho_socket_sendto(sock, addr, uEchoUdpPort, msg, msgLen);
  }

  return false;
}
