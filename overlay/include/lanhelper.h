// Ported from LANHelper-Tesla (matteofo/LANHelper-Tesla), itself originally
// written for https://github.com/matthew-5pl/LANHelper. Trimmed to just the
// network-profile helpers this overlay's menu actually calls (genIp,
// defaultIP, setIp) -- the original file's standalone-console-app leftovers
// and editor-only shim aren't relevant inside a Tesla overlay.
#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <switch.h>

void genIp(char* out, int* outip) {
    srand(time(0));
    int ip_part1 = 10;
    int ip_part2 = 13;
    int ip_part3;
    int ip_part4;
    do {
        ip_part3 = rand() % 255;
        ip_part4 = rand() % 254;
    } while(ip_part3 == 37 && ip_part4 == 1);

    outip[0] = ip_part1;
    outip[1] = ip_part2;
    outip[2] = ip_part3;
    outip[3] = ip_part4;
    sprintf(out, "%d.%d.%d.%d", ip_part1, ip_part2, ip_part3, ip_part4);
}

void defaultIP() {
    NifmNetworkProfileData profile;
    nifmGetCurrentNetworkProfile(&profile);

    // IP Auto ON
    profile.ip_setting_data.ip_address_setting.is_automatic = (u8)(1);

    // DNS Auto OFF
    profile.ip_setting_data.dns_setting.is_automatic = (u8)(0);

    //DNS 1 163.172.141.219
    profile.ip_setting_data.dns_setting.primary_dns_server.addr[0] = (u8)(163);
    profile.ip_setting_data.dns_setting.primary_dns_server.addr[1] = (u8)(172);
    profile.ip_setting_data.dns_setting.primary_dns_server.addr[2] = (u8)(141);
    profile.ip_setting_data.dns_setting.primary_dns_server.addr[3] = (u8)(219);

    //DNS 2 207.246.121.77
    profile.ip_setting_data.dns_setting.secondary_dns_server.addr[0] = (u8)(207);
    profile.ip_setting_data.dns_setting.secondary_dns_server.addr[1] = (u8)(246);
    profile.ip_setting_data.dns_setting.secondary_dns_server.addr[2] = (u8)(121);
    profile.ip_setting_data.dns_setting.secondary_dns_server.addr[3] = (u8)(77);

    nifmSetNetworkProfile(&profile, &profile.uuid);
    nifmSetWirelessCommunicationEnabled(true);
}

Result setIp(const int* ip) {
    NifmNetworkProfileData profile;
    nifmGetCurrentNetworkProfile(&profile);

    // IP Auto OFF
    profile.ip_setting_data.ip_address_setting.is_automatic = (u8)(0);

    // IP
    for(int i = 0; i < 4; i++) {
        profile.ip_setting_data.ip_address_setting.current_addr.addr[i] = (u8)ip[i];
    }

    //Subnet Mask 255.255.0.0
    profile.ip_setting_data.ip_address_setting.subnet_mask.addr[0] = (u8)(255);
    profile.ip_setting_data.ip_address_setting.subnet_mask.addr[1] = (u8)(255);
    profile.ip_setting_data.ip_address_setting.subnet_mask.addr[2] = (u8)(0);
    profile.ip_setting_data.ip_address_setting.subnet_mask.addr[3] = (u8)(0);

    // Gateway 10.13.37.1
    profile.ip_setting_data.ip_address_setting.gateway.addr[0] = (u8)(10);
    profile.ip_setting_data.ip_address_setting.gateway.addr[1] = (u8)(13);
    profile.ip_setting_data.ip_address_setting.gateway.addr[2] = (u8)(37);
    profile.ip_setting_data.ip_address_setting.gateway.addr[3] = (u8)(1);

    // DNS Auto OFF
    profile.ip_setting_data.dns_setting.is_automatic = (u8)(0);

    //DNS 1 163.172.141.219
    profile.ip_setting_data.dns_setting.primary_dns_server.addr[0] = (u8)(163);
    profile.ip_setting_data.dns_setting.primary_dns_server.addr[1] = (u8)(172);
    profile.ip_setting_data.dns_setting.primary_dns_server.addr[2] = (u8)(141);
    profile.ip_setting_data.dns_setting.primary_dns_server.addr[3] = (u8)(219);

    //DNS 2 207.246.121.77
    profile.ip_setting_data.dns_setting.secondary_dns_server.addr[0] = (u8)(207);
    profile.ip_setting_data.dns_setting.secondary_dns_server.addr[1] = (u8)(246);
    profile.ip_setting_data.dns_setting.secondary_dns_server.addr[2] = (u8)(121);
    profile.ip_setting_data.dns_setting.secondary_dns_server.addr[3] = (u8)(77);

    Result res = nifmSetNetworkProfile(&profile, &profile.uuid);
    nifmSetWirelessCommunicationEnabled(true);

    return res;
}
