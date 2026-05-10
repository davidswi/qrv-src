/*
 * PCI server for QRV Operating System — startup, resmgr loop, and main entry
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2008, 2009, QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include "pci_globals.h"

/**************************************************************************/
/* Initialise all variables and scan the PCI bus(ses) for devices.        */
/**************************************************************************/

int PCI_Startup(void)
{
    int i, status;
    tPciDevice *device;
    pci_bus_t *bus;
    tBusMap *map, *peer;
    uint64_t io_size, mem_size, pref_size;
    uint64_t tot_mem_size, tot_mem_reqd;
#ifdef	__X86__
    uint32_t tmp;

    (*pci_drivers->entry->version) (ll_handle, &tmp, &version, &hardware);
#else
    version = 0x210;
    hardware = 0;
#endif

    DEBUGFUNC();
    lastbus = endbus = cardbus = 0;
    numdevices = 0;
    listcount = 0;
    clast_bus = clast_devfn = 0xff;
    DeviceHead = DeviceTail = NULL;
    io_size = mem_size = pref_size = 0;

    if (find_ranges()) {
        return -1;
    }

    if (scan_all() != PCI_SUCCESS || lastbus == 0) {    //No PCI found!
        return -1;
    }

    /* Scan through all the devices and configure the bridges */

    for (i = 1; i < lastbus; i++) {
        if ((map = find_bus((uint8_t)i)) == NULL)
            continue;
        if (map->io_reqd) {
            if (map->io_reqd < KB4) {
                io_size += KB4;
                map->io_reqd = KB4;
            } else {
                if (map->io_reqd % KB4) {
                    map->io_reqd += KB4;
                    map->io_reqd &= ~((uint64_t)KB4 - 1);
                }
            }
            io_size += map->io_reqd;
        }
        if (map->mem_reqd) {
            if (map->mem_reqd < MEG1) {
                mem_size += MEG1;
                map->mem_reqd = MEG1;
            } else {
                if (map->mem_reqd % MEG1) {
                    map->mem_reqd += MEG1;
                    map->mem_reqd &= ~((uint64_t)MEG1 - 1);
                }
            }
            mem_size += map->mem_reqd;
        }
        if (map->pref_reqd) {
            if (map->pref_reqd < MEG1) {
                pref_size += MEG1;
                map->pref_reqd = MEG1;
            } else {
                if (map->pref_reqd % MEG1) {
                    map->pref_reqd += MEG1;
                    map->pref_reqd &= ~((uint64_t)MEG1 - 1);
                }
            }
            pref_size += map->pref_reqd;
        }
    }
    if (verbose > 2)
        pci_slogf(_SLOGC_PCI, _SLOG_DEBUG1, "I/O reqd 0x%llx - Mem reqd 0x%llx - Pref reqd 0x%llx",
                  io_size, mem_size, pref_size);

    tot_mem_size = mem_cpu_high - mem_cpu_low;
    tot_mem_reqd = mem_size + pref_size;
    if (tot_mem_reqd > tot_mem_size) {
        pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "Memory required (0x%llx) is > memory size (0x%llx)",
                  tot_mem_reqd, tot_mem_size);
    }

    if (io_size) {
        if (setup_pci_io(io_size))
            return -1;
    }

    if (mem_size) {
        if (setup_pci_mem(mem_size))
            return -1;
    }

    if (pref_size) {
        if (setup_pci_pref(pref_size))
            return -1;
    }

    device = DeviceHead;
    while (device) {
        if (((device->ClassCode & 0xff0000) == PCI_CLASS_BRIDGE)
            && (device->DevFuncNumber & 7) == 0) {
            if ((map = find_bus(device->bmap->secondary_bus)) == NULL)
                return -1;
            bus = map->pci_bus;
            if (verbose > 2) {
                pci_slogf(_SLOGC_PCI, _SLOG_INFO, "Busmap Pri 0x%x - Sec 0x%x - Sub 0x%x",
                          map->primary_bus, map->secondary_bus, map->subordinate_bus);
                pci_slogf(_SLOGC_PCI, _SLOG_INFO, "I/O Start 0x%llx - I/O End 0x%llx",
                          map->io_start, map->io_end);
                pci_slogf(_SLOGC_PCI, _SLOG_INFO, "Mem Start 0x%llx - Mem End 0x%llx",
                          map->mem_start, map->mem_end);
                pci_slogf(_SLOGC_PCI, _SLOG_INFO, "I/O 0x%llx - Mem 0x%llx - Pref 0x%llx",
                          map->io_reqd, map->mem_reqd, map->pref_reqd);
            }
            if ((status = (*pci_drivers->entry->cnfg_bridge) (ll_handle,
                                                              device->BusNumber,
                                                              device->DevFuncNumber,
                                                              bus)) != PCI_SUCCESS) {
                pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "%s: Unable to configure bridge", __FUNCTION__);
                return status;
            }
        }
        device = device->next;
    }

    if (verbose) {
        map = bus_map[0];
        while (map) {
            pci_slogf(_SLOGC_PCI, _SLOG_INFO, "Map %p - Next %p - Prev %p - Peer %p",
                      map, map->next, map->prev, map->peer);
            pci_slogf(_SLOGC_PCI, _SLOG_INFO, "Prim 0x%x - Sec 0x%x - Sub 0x%x",
                      map->primary_bus, map->secondary_bus, map->subordinate_bus);
            if (map->peer) {
                peer = map->peer;
                while (peer) {
                    pci_slogf(_SLOGC_PCI, _SLOG_INFO, "Peer %p - Next %p - Prev %p - Peer %p",
                              peer, peer->next, peer->prev, peer->peer);
                    pci_slogf(_SLOGC_PCI, _SLOG_INFO, "Prim 0x%x - Sec 0x%x - Sub 0x%x",
                              peer->primary_bus, peer->secondary_bus, peer->subordinate_bus);
                    peer = peer->peer;
                }
            }
            map = map->next;
        }
    }

    return PCI_SUCCESS;
}

/**************************************************************************/
/* Allocate an ocb for this open, attach a device list buffer to it.      */
/**************************************************************************/

IOFUNC_OCB_T *PCI_OcbCalloc(resmgr_context_t *ctp, iofunc_attr_t *attr)
{
    tPciDevList *ocb;

    DEBUGFUNC();
    if (verbose)
        pci_slogf(_SLOGC_PCI, _SLOG_INFO, "io_open for id = 0x%x", ctp->rcvid);

    if ((ocb = calloc(1, sizeof(*ocb))) == NULL) {
        if (verbose) {
            pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "%s: couldn't allocate %d bytes", __FUNCTION__,
                      sizeof(*ocb));
        }
        return NULL;
    }

    return ocb;
}

/**************************************************************************/
/* Free the ocb allocated above as well as the device list buffer.        */
/**************************************************************************/

void PCI_OcbFree(IOFUNC_OCB_T *list)
{
    int i;

    DEBUGFUNC();
    if (verbose) {
        pci_slogf(_SLOGC_PCI, _SLOG_INFO, "io_close_ocb");
    }

    for (i = 0; i < NUM_DEVICES; i++) {
        if (list->dev_list[i]) {
            PCI_detach_device(list->dev_list[i], list, 1);
        }
    }

    free(list);
}

/**************************************************************************/
/* Handle user I/O messages.                                              */
/**************************************************************************/

int PCI_IoMsg(resmgr_context_t *ctp, io_msg_t *msg, IOFUNC_OCB_T *ocb, iofunc_attr_t *attr)
{
    union _pci_data *data =
        ((void *) (sizeof(msg->i) + sizeof(struct _pci_reply_hdr) + (char *) (&msg->i)));
    uint32_t t1 = 0, t2 = 0, t3 = 0;
    uint8_t bus = 0, devfn = 0;
    int ret, reply_length = 0;
    int local_errno, type;
    tPciDevice *handle, *device = DeviceHead;
    int (*rout)(uint8_t, uint8_t, uint32_t, uint32_t, void *);
    struct _pci_message msg_reply;

    if (msg->i.mgrid != _IOMGR_PCI)
        return ENOSYS;

    local_errno = EOK;
    memcpy((char *) &msg_reply, (char *) &msg->i, msg->i.combine_len);
//  if (verbose > 2)
//      pci_slogf (_SLOGC_PCI, _SLOG_INFO, "Message type %d - id = 0x%x", msg->i.subtype, ctp->rcvid);
    switch (msg->i.subtype) {
    case IOM_PCI_READ_CONFIG_BYTE:
        ret =
            PCI_read_config8((uint8_t)data->config.bus, (uint8_t)data->config.devfunc,
                             data->config.offset, data->config.count,
                             (char *) &msg_reply.msg.config.buffer);
        reply_length += (int)sizeof(struct _pci_config);
        break;
    case IOM_PCI_READ_CONFIG_WORD:
        ret =
            PCI_read_config16((uint8_t)data->config.bus, (uint8_t)data->config.devfunc,
                              data->config.offset, data->config.count,
                              (char *) &msg_reply.msg.config.buffer);
        reply_length += (int)sizeof(struct _pci_config);
        break;
    case IOM_PCI_READ_CONFIG_DWORD:
        ret =
            PCI_read_config32((uint8_t)data->config.bus, (uint8_t)data->config.devfunc,
                              data->config.offset, data->config.count,
                              (char *) &msg_reply.msg.config.buffer);
        reply_length += (int)sizeof(struct _pci_config);
        break;
    case IOM_PCI_WRITE_CONFIG_BYTE:
        ret =
            PCI_write_config8((uint8_t)data->config.bus, (uint8_t)data->config.devfunc,
                              data->config.offset, data->config.count,
                              (char *) &data->config.buffer);
        break;
    case IOM_PCI_WRITE_CONFIG_WORD:
        ret =
            PCI_write_config16((uint8_t)data->config.bus, (uint8_t)data->config.devfunc,
                               data->config.offset, data->config.count,
                               (char *) &data->config.buffer);
        break;
    case IOM_PCI_WRITE_CONFIG_DWORD:
        ret =
            PCI_write_config32((uint8_t)data->config.bus, (uint8_t)data->config.devfunc,
                               data->config.offset, data->config.count,
                               (char *) &data->config.buffer);
        break;
    case IOM_PCI_READ_CONFIG_HANDLE:
    case IOM_PCI_WRITE_CONFIG_HANDLE:
        type = msg->i.subtype == IOM_PCI_READ_CONFIG_HANDLE ? 0 : 1;
        handle = (tPciDevice *) data->config_hdl.handle;
        rout = NULL;
        ret = PCI_DEVICE_NOT_FOUND;
        while (device) {
            if (device == handle) {
                bus = device->BusNumber;
                devfn = device->DevFuncNumber;
                switch (data->config_hdl.size) {
                case 1:        //Byte
                    rout = type ? PCI_write_config8 : PCI_read_config8;
                    break;
                case 2:        //Word
                    rout = type ? PCI_write_config16 : PCI_read_config16;
                    break;
                case 4:        //DWord
                    rout = type ? PCI_write_config32 : PCI_read_config32;
                    break;
                default:
                    rout = NULL;
                    break;
                }
                if (rout) {
                    ret = (*rout) (bus, devfn, data->config_hdl.offset,
                                   data->config_hdl.count,
                                   (char *) &msg_reply.msg.config_hdl.buffer);
                    reply_length += (int)sizeof(struct _pci_config_hdl);
                }
                break;
            }
            device = device->next;
        }
        break;
    case IOM_PCI_FIND_DEVICE:
        ret =
            PCI_find_device(data->device.deviceid, data->device.vendorid, data->device.index, &bus,
                            &devfn);
        msg_reply.msg.device.busnum = bus;
        msg_reply.msg.device.devfuncnum = devfn;
        reply_length += (int)sizeof(struct _pci_device);
        break;
    case IOM_PCI_FIND_CLASS:
        ret = PCI_find_class(data->class.class, data->class.index, &bus, &devfn);
        msg_reply.msg.class.busnum = bus;
        msg_reply.msg.class.devfuncnum = devfn;
        reply_length += (int)sizeof(struct _pci_class);
        break;
    case IOM_PCI_BIOS_PRESENT:
        ret = pci_bios_present(&t1, &t2, &t3);
        msg_reply.msg.present.lastbus = t1;
        msg_reply.msg.present.version = t2;
        msg_reply.msg.present.hardware = t3;
        reply_length += (int)sizeof(struct _pci_present);
        break;
    case IOM_PCI_MAP_ADDRESS:{
            uint64_t addr;

            ret =
                (*pci_drivers->entry->map_addr) (ll_handle, data->map.pciaddr, &addr,
                                                 data->map.flags);
            msg_reply.msg.map.cpuaddr = (uint32_t)addr;
            reply_length += (int)sizeof(struct _pci_map);
        }
        break;
    case IOM_PCI_GET_VERSION:
        ret = PCI_GetVersion(&msg_reply.msg.version.version, &msg_reply.msg.version.numdevices);
        reply_length += (int)sizeof(struct _pci_version);
        break;
    case IOM_PCI_ATTACH_DEVICE:
        msg_reply.msg.lock.handle = PCI_attach_device(data->lock.handle,
                                                      data->lock.flags, data->lock.idx,
                                                      &msg_reply.msg.lock.configbuffer, ocb,
                                                      &local_errno);
        reply_length += msg_reply.msg.lock.handle ? (int)sizeof(struct _pci_attach) : 0;
        ret = reply_length ? PCI_SUCCESS : PCI_DEVICE_NOT_FOUND;
        break;
    case IOM_PCI_DETACH_DEVICE:
        ret = PCI_detach_device(data->unlock.handle, ocb, 0);
        break;
    case IOM_PCI_MAP_IRQ:
        ret = (*pci_drivers->entry->map_irq) (ll_handle, data->map_irq.bus,
                                              data->map_irq.devfunc, data->map_irq.intno,
                                              data->map_irq.intpin, PCI_MAP_IRQ);
        break;
    case IOM_PCI_RESCAN_BUS:
        ret = rescan();
        break;
    case IOM_PCI_IRQ_ROUTING_OPTIONS:
        ret =
            (*pci_drivers->entry->routing_options) ((struct _pci_route_buffer *) &msg_reply.msg.
                                                    route_opt.buf_size,
                                                    (uint16_t *) & msg_reply.msg.route_opt.
                                                    irq_info);
        reply_length += (ret == PCI_SUCCESS) ? (int)sizeof(struct _pci_route_opt) : 0;
        break;
    case IOM_PCI_MSIX_ENABLE:
        ret = pci_msix_enable(data->msix.handle, data->msix.nirq_req,
                              &msg_reply.msg.msix.nirq_got,
                              msg_reply.msg.msix.irqlist);
        if (ret == PCI_SUCCESS)
            reply_length += (int)sizeof(struct _pci_msix);
        break;
    case IOM_PCI_MSIX_DISABLE:
        ret = pci_msix_disable(data->msix.handle);
        break;
    default:
        local_errno = ENOSYS;
        ret = PCI_SUCCESS;
        break;
    }
    if (local_errno != EOK)
        return local_errno;
    _RESMGR_STATUS(ctp, local_errno);
    msg_reply.rep_hdr.reply_status = (uint32_t)ret;
    reply_length += (int)sizeof(struct _pci_reply_hdr);
    msg_reply.rep_hdr.reply_length = (uint32_t)reply_length;
    msg_reply.msg_hdr.i.combine_len = (uint16_t)(reply_length + (int)sizeof(io_msg_t));
    SETIOV(ctp->iov, &msg_reply, (size_t)reply_length + sizeof(io_msg_t));
    MsgReplyv(ctp->rcvid, ret, ctp->iov, 1);
    return _RESMGR_NOREPLY;
}

/**************************************************************************/
/*                                                                        */
/**************************************************************************/

void pci_signal_handler(int signo)
{
    tPciDriver *pdrvr;

    if (signo == SIGTERM) {
        // for each driver call detach
        pdrvr = pci_drivers;
        for (; pdrvr; pdrvr = pdrvr->next) {
            if (pdrvr->entry->detach) {
                pci_slogf(_SLOGC_PCI, _SLOG_INFO, "%s shutting down pci %p", progname,
                          pdrvr->hdl);
                pdrvr->entry->detach(pdrvr->hdl);
            }
        }
        exit(0);
    }
}

/**************************************************************************/
/*                                                                        */
/**************************************************************************/

void pci_resmgr_loop(resmgr_context_t *ctp)
{
    while (1) {
        if ((resmgr_block(ctp)) == NULL) {
            pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "%s: block error", __FUNCTION__);
            exit(EXIT_FAILURE);
        }
        resmgr_handler(ctp);
    }
}

/**************************************************************************/
/*                                                                        */
/**************************************************************************/

int main(int argc, char **argv)
{
    int c;
    char *p, *options_str = NULL;
    iofunc_attr_t io_attr;
    resmgr_connect_funcs_t connect_funcs;
    dispatch_t *dpp;
    resmgr_attr_t resmgr_attr;
    resmgr_context_t *ctp;
    iofunc_mount_t io_mount;
    iofunc_funcs_t io_ocb_funcs;

    pci_drivers = NULL;
    scan_buses = MAX_BUSES;

    // Enable IO capability.
    if (ThreadCtl(QRV_TCTL_IO, NULL) == -1) {
        pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "%s ThreadCtl", progname);
        return EPERM;
    }

    if ((dpp = dispatch_create()) == NULL) {
        pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "%s: Unable to allocate dispatch context.", argv[0]);
        exit(EXIT_FAILURE);
    }

    memset(&resmgr_attr, 0, sizeof resmgr_attr);
    resmgr_attr.nparts_max = 20;
    resmgr_attr.msg_max_size = 0;

    // process args

    while (optind < argc) {
        if ((c = getopt(argc, argv, "Bb:c:DhmMn:pP:vx")) == -1) {
            optind++;
            continue;
        }

        switch (c) {
        case 'b':
            scan_buses = atoi(optarg);
            break;
        case 'B':
            enum_xtrans_bridge = 1;
            break;

        case 'c':
            class_override = atoi(optarg);
            if ((class_override & 3) == 0) {
                pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "-c value must be 1, 2 or 3");
                exit(EXIT_FAILURE);
            }
            break;

        case 'D':
            enable_crt_msi = 1;
            pci_slogf(_SLOGC_PCI, _SLOG_WARNING, "%s enabling MSI for video", progname);
            break;

        case 'h':
            hw_override = 1;
            break;

        case 'm':
            map_irqs ^= 1;      //Flip the flag
            break;

        case 'M':
            use_msi = 0;
            pci_slogf(_SLOGC_PCI, _SLOG_WARNING, "%s MSI is turned off", progname);
            break;

        case 'n':
            max_msi = atoi(optarg);
            switch (max_msi) {
            case 1:
            case 2:
            case 4:
            case 8:
            case 16:
            case 32:
                pci_slogf(_SLOGC_PCI, _SLOG_INFO, "max msi set to %d", max_msi);
                break;
            default:
                pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "Incorrect value for max_msi %d", max_msi);
                return -1;
            }

        case 'p':
            program_display_device = 1;
            break;

        case 'P':
            pci_ex_bar = strtoul(optarg, &p, 0);
            if (*p == ':')
                pci_ex_size = (uint32_t)strtoul(p + 1, &p, 0);
            else
                pci_ex_size = PCI_EX_SIZE_DEFAULT;
            break;

        case 'v':
            verbose++;
            break;

        case 'x':
            dont_touch = 1;
            break;

        default:
            pci_slogf(_SLOGC_PCI, _SLOG_WARNING, "%s unknown option", progname);
            break;
        }
    }

    /* Attach the ECAM driver directly (no DLL loading) */
    {
        tPciDriver *pdrvr = calloc(1, sizeof(tPciDriver));
        if (pdrvr && !ecam_entry.attach(options_str, &pdrvr->hdl)) {
            ll_handle = pdrvr->hdl;
            pci_drivers = pdrvr;
            pdrvr->entry = &ecam_entry;
        } else {
            pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "%s ECAM attach failed!", progname);
            exit(EXIT_FAILURE);
        }
    }

    memset((char *) &io_mount, 0, sizeof(io_mount));
    memset((char *) &io_ocb_funcs, 0, sizeof(iofunc_funcs_t));
    io_ocb_funcs.nfuncs = _IOFUNC_NFUNCS;
    io_ocb_funcs.ocb_calloc = &PCI_OcbCalloc;
    io_ocb_funcs.ocb_free = &PCI_OcbFree;
    io_mount.funcs = &io_ocb_funcs;
    iofunc_attr_init(&io_attr, 0600 | S_IFCHR, NULL, NULL);
    io_attr.mount = &io_mount;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs, _RESMGR_IO_NFUNCS, &io_funcs);
    io_funcs.msg = (void *) &PCI_IoMsg;

    // initialize configuration manager
    if (PCI_Startup() != PCI_SUCCESS) {
        pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "%s PCI_Startup failed!", progname);
        exit(EXIT_FAILURE);
    }

    if (resmgr_attach
        (dpp, &resmgr_attr, "/dev/pci", _FTYPE_ANY, 0, &connect_funcs, &io_funcs, &io_attr) == -1) {
        pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "resmgr_pathname_attach failed");
        exit(EXIT_FAILURE);
    }

    if ((ctp = resmgr_context_alloc(dpp)) == NULL) {
        pci_slogf(_SLOGC_PCI, _SLOG_ERROR, "Could not allocate resmgr context");
        exit(EXIT_FAILURE);
    }
    procmgr_detach(EXIT_SUCCESS);

    signal(SIGTERM, pci_signal_handler);
    pci_resmgr_loop(ctp);

    exit(EXIT_SUCCESS);
}
