// canon-status: read one IVEC GetStatusResponse from a Canon PIXMA over USB (bulk-IN).
// Read-only: sends nothing to the printer.
// Build: clang -O2 canon-status.c -o canon-status -I/opt/homebrew/include/libusb-1.0 -L/opt/homebrew/lib -lusb-1.0
#include <libusb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[])
{
  int vid = 0x04a9, pid = argc > 1 ? (int)strtol(argv[1], NULL, 16) : 0x173a;
  libusb_context *ctx;
  libusb_device_handle *h;
  libusb_device *dev;
  struct libusb_config_descriptor *cfg;
  int iface = -1, ep_in = -1, r, total = 0, i, j, k;
  unsigned char buf[65536];

  if (libusb_init(&ctx)) return 1;
  h = libusb_open_device_with_vid_pid(ctx, vid, pid);
  if (!h) { fprintf(stderr, "device %04x:%04x not found/openable\n", vid, pid); return 1; }
  dev = libusb_get_device(h);
  if (libusb_get_active_config_descriptor(dev, &cfg)) return 1;
  for (i = 0; i < cfg->bNumInterfaces && iface < 0; i ++)
    for (j = 0; j < cfg->interface[i].num_altsetting && iface < 0; j ++)
    {
      const struct libusb_interface_descriptor *a = &cfg->interface[i].altsetting[j];
      if (a->bInterfaceClass != 7) continue;              // printer class
      for (k = 0; k < a->bNumEndpoints; k ++)
        if ((a->endpoint[k].bEndpointAddress & 0x80) && (a->endpoint[k].bmAttributes & 3) == 2)
        { iface = a->bInterfaceNumber; ep_in = a->endpoint[k].bEndpointAddress; }
    }
  libusb_free_config_descriptor(cfg);
  if (iface < 0) { fprintf(stderr, "no bidirectional printer interface\n"); return 1; }
  if ((r = libusb_claim_interface(h, iface))) { fprintf(stderr, "claim failed: %s\n", libusb_error_name(r)); return 1; }
  for (i = 0; i < 4; i ++)
  {
    int got = 0;
    r = libusb_bulk_transfer(h, (unsigned char)ep_in, buf + total, (int)sizeof(buf) - total - 1, &got, 3000);
    total += got;
    if (r && r != LIBUSB_ERROR_TIMEOUT) { fprintf(stderr, "read: %s\n", libusb_error_name(r)); break; }
    if (got == 0 || strstr((char *)buf, "</cmd>")) break;
  }
  buf[total] = 0;
  libusb_release_interface(h, iface);
  libusb_close(h);
  libusb_exit(ctx);
  fprintf(stderr, "iface %d ep 0x%02x, %d bytes\n", iface, ep_in, total);
  fwrite(buf, 1, (size_t)total, stdout);
  putchar('\n');
  return total > 0 ? 0 : 2;
}
