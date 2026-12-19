/******************************************************************
 *
 * uEcho for C
 *
 * Copyright (C) The uecho Authors 2015
 *
 * This is licensed under BSD-style license, see file COPYING.
 *
 ******************************************************************/

#include <boost/test/unit_test.hpp>
#include <uecho/frame/server.h>
#include <uecho/net/interface.h>
#include <uecho/const.h>

BOOST_AUTO_TEST_CASE(ServerTest)
{
  uEchoServer* server = uecho_server_new();

  BOOST_REQUIRE(server);
  BOOST_REQUIRE(uecho_server_start(server));
  BOOST_REQUIRE(uecho_server_isrunning(server));
  BOOST_REQUIRE(uecho_server_stop(server));

  uecho_server_delete(server);
}

BOOST_AUTO_TEST_CASE(ServerRestartsWithIdleReceivers)
{
  uEchoServer* server = uecho_server_new();

  BOOST_REQUIRE(server);
  BOOST_REQUIRE(uecho_server_start(server));
  // Allow the idle multicast and unicast workers to enter receive.
  uecho_sleep(50);
  BOOST_REQUIRE(uecho_server_start(server));
  BOOST_CHECK(uecho_server_isrunning(server));
  uecho_sleep(50);
  BOOST_REQUIRE(uecho_server_stop(server));
  BOOST_CHECK(!uecho_server_isrunning(server));

  BOOST_REQUIRE(uecho_server_delete(server));
}

BOOST_AUTO_TEST_CASE(UdpServerTest)
{
  uEchoNetworkInterfaceList* netIfList = uecho_net_interfacelist_new();

  BOOST_REQUIRE(0 < uecho_net_gethostinterfaces(netIfList));

  if (uecho_net_gethostinterfaces(netIfList) <= 0) {
    uecho_net_interfacelist_delete(netIfList);
    return;
  }

  uEchoNetworkInterface* netIf = uecho_net_interfacelist_gets(netIfList);
  const char* bindAddr = uecho_net_interface_getaddress(netIf);

  uEchoUdpServer* server = uecho_udp_server_new();
  BOOST_REQUIRE(server);

  BOOST_REQUIRE(uecho_udp_server_open(server, bindAddr));
  BOOST_REQUIRE(uecho_udp_server_start(server));
  BOOST_REQUIRE(uecho_udp_server_stop(server));

  BOOST_REQUIRE(uecho_udp_server_delete(server));

  uecho_net_interfacelist_delete(netIfList);
}

BOOST_AUTO_TEST_CASE(McastServerTest)
{
  uEchoNetworkInterfaceList* netIfList = uecho_net_interfacelist_new();

  BOOST_REQUIRE(0 < uecho_net_gethostinterfaces(netIfList));

  if (uecho_net_gethostinterfaces(netIfList) <= 0) {
    uecho_net_interfacelist_delete(netIfList);
    return;
  }

  uEchoNetworkInterface* netIf = uecho_net_interfacelist_gets(netIfList);
  const char* bindAddr = uecho_net_interface_getaddress(netIf);

  uEchoMcastServer* server = uecho_mcast_server_new();
  BOOST_REQUIRE(server);

  BOOST_REQUIRE(uecho_mcast_server_open(server, bindAddr));
  BOOST_REQUIRE(uecho_mcast_server_start(server));
  BOOST_REQUIRE(uecho_mcast_server_stop(server));

  BOOST_REQUIRE(uecho_mcast_server_delete(server));

  uecho_net_interfacelist_delete(netIfList);
}

BOOST_AUTO_TEST_CASE(UdpServerListTest)
{
  uEchoUdpServerList* servers = uecho_udp_serverlist_new();

  BOOST_REQUIRE(servers);
  BOOST_REQUIRE(uecho_udp_serverlist_open(servers));
  BOOST_REQUIRE(uecho_udp_serverlist_start(servers));
  BOOST_REQUIRE(uecho_udp_serverlist_isrunning(servers));
  BOOST_REQUIRE(uecho_udp_serverlist_stop(servers));

  uecho_udp_serverlist_delete(servers);
}

BOOST_AUTO_TEST_CASE(McastServerListTest)
{
  uEchoMcastServerList* servers = uecho_mcast_serverlist_new();

  BOOST_REQUIRE(servers);
  BOOST_REQUIRE(uecho_mcast_serverlist_open(servers));
  BOOST_REQUIRE(uecho_mcast_serverlist_start(servers));
  BOOST_REQUIRE(uecho_mcast_serverlist_isrunning(servers));
  BOOST_REQUIRE(uecho_mcast_serverlist_stop(servers));

  uecho_mcast_serverlist_delete(servers);
}

BOOST_AUTO_TEST_CASE(UdpServerListUsesRouteBoundSourcePort)
{
  uEchoUdpServerList* servers = uecho_udp_serverlist_new();
  BOOST_REQUIRE(servers);
  byte payload[] = { 0x5A };
  bool requireBoundRoute = true;
  BOOST_CHECK(!uecho_udp_serverlist_sendto(servers, UECHO_NET_IPV4_LOOPBACK, payload, sizeof(payload), &requireBoundRoute));
  BOOST_CHECK(!requireBoundRoute); // Legacy fallback still applies without a UDP server.

  uEchoUdpServer* other = uecho_udp_server_new();
  BOOST_REQUIRE(other);
  other->socket = uecho_socket_dgram_new();
  BOOST_REQUIRE(other->socket);
  // This synthetic list entry has unrelated metadata and has no route socket.
  uecho_socket_setaddress(other->socket, "192.0.2.1");
  uecho_udp_serverlist_add(servers, other);
  BOOST_CHECK(!uecho_udp_serverlist_sendto(servers, UECHO_NET_IPV4_LOOPBACK, payload, sizeof(payload), &requireBoundRoute));
  BOOST_CHECK(requireBoundRoute); // Never fall back to an ephemeral port here.

  uEchoUdpServer* routed = uecho_udp_server_new();
  BOOST_REQUIRE(routed);
  BOOST_REQUIRE(uecho_udp_server_open(routed, UECHO_NET_IPV4_LOOPBACK));
  uecho_udp_serverlist_add(servers, routed);
  BOOST_REQUIRE(uecho_socket_settimeout(routed->socket, 1));
  BOOST_REQUIRE(uecho_udp_serverlist_sendto(servers, UECHO_NET_IPV4_LOOPBACK, payload, sizeof(payload), &requireBoundRoute));
  BOOST_CHECK(requireBoundRoute);

  uEchoDatagramPacket* packet = uecho_socket_datagram_packet_new();
  BOOST_REQUIRE(packet);
  BOOST_REQUIRE_EQUAL(uecho_socket_recv(routed->socket, packet), sizeof(payload));
  BOOST_CHECK_EQUAL(uecho_socket_datagram_packet_getremoteport(packet), uEchoUdpPort);
  BOOST_CHECK_EQUAL(uecho_socket_datagram_packet_getremoteaddress(packet), UECHO_NET_IPV4_LOOPBACK);
  BOOST_CHECK_EQUAL(uecho_socket_datagram_packet_getdata(packet)[0], payload[0]);
  uecho_socket_datagram_packet_delete(packet);
  uecho_udp_serverlist_delete(servers);
}
