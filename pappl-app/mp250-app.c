//
// Canon PIXMA MP250 printer application: PAPPL (IPP front end) + libgutenprint (rendering).
// No CUPS driver / PPD involved.
//
// Licensed under GPL v2 or later (links against Gutenprint) / Apache 2.0 (PAPPL).
//

#include <pappl/pappl.h>
#include <gutenprint/gutenprint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <time.h>

#define DRIVER_NAME "canon-mp250"
#define STP_DRIVER  "bjc-MP250-series"

typedef struct mp_job_s
{
  stp_vars_t     *vars;                 // Gutenprint variables
  bool           started;               // stp_start_job() called?
  unsigned       width, height;         // Raster size in pixels
  unsigned       bpl;                   // Bytes per input line
  unsigned       bpp;                   // Bytes per input pixel (1 or 3)
  unsigned char  *buf;                  // Whole page raster
  int            crop_l, crop_t;        // Crop offsets (pixels)
  int            out_w, out_h;          // Cropped image size (pixels)
  stp_image_t    image;                 // Gutenprint image wrapper
  pappl_device_t *device;
  pappl_job_t    *job;
  size_t         sent;                  // Bytes written to device
} mp_job_t;

static pappl_pr_driver_t drivers[] =
{
  { DRIVER_NAME, "Canon PIXMA MP250 (Gutenprint)",
    "MFG:Canon;CMD:BJL,BJRaster3,BSCCe,IVEC,IVECPLI;MDL:MP250 series;", NULL }
};

static const char * const media_list[] =
{
  "iso_a4_210x297mm", "na_letter_8.5x11in", "iso_a5_148x210mm", "iso_a6_105x148mm",
  "na_legal_8.5x14in", "na_5x7_5x7in", "na_index-4x6_4x6in", "iso_b5_176x250mm"
};

// ---- Gutenprint image callbacks ----
static void im_noop(stp_image_t *i) { (void)i; }
static int im_width(stp_image_t *i) { return (((mp_job_t *)i->rep)->out_w); }
static int im_height(stp_image_t *i) { return (((mp_job_t *)i->rep)->out_h); }
static const char *im_appname(stp_image_t *i) { (void)i; return ("canon-mp250-app"); }

static stp_image_status_t im_get_row(stp_image_t *i, unsigned char *data, size_t limit, int row)
{
  mp_job_t *m = (mp_job_t *)i->rep;
  const unsigned char *src;
  int x;

  if (row < 0 || row >= m->out_h)
    return (STP_IMAGE_STATUS_ABORT);

  src = m->buf + (size_t)(m->crop_t + row) * m->bpl + (size_t)m->crop_l * m->bpp;
  (void)limit;
  memcpy(data, src, (size_t)m->out_w * m->bpp);
  (void)x;
  return (STP_IMAGE_STATUS_OK);
}

static void out_func(void *data, const char *buf, size_t bytes)
{
  mp_job_t *m = (mp_job_t *)data;
  ssize_t n = papplDeviceWrite(m->device, buf, bytes);
  m->sent += (n > 0) ? (size_t)n : 0;
  if (getenv("MP250_DUMP"))
  {
    FILE *fp = fopen(getenv("MP250_DUMP"), "ab");
    if (fp) { fwrite(buf, 1, bytes, fp); fclose(fp); }
  }
  if (n < 0 || (size_t)n != bytes)
    papplLogJob(m->job, PAPPL_LOGLEVEL_ERROR, "USB write failed: %ld of %lu bytes", (long)n, (unsigned long)bytes);
}

static void err_func(void *data, const char *buf, size_t bytes)
{
  mp_job_t *m = (mp_job_t *)data;
  char tmp[512];
  size_t n = bytes < sizeof(tmp) - 1 ? bytes : sizeof(tmp) - 1;
  memcpy(tmp, buf, n);
  tmp[n] = '\0';
  papplLogJob(m->job, PAPPL_LOGLEVEL_DEBUG, "Gutenprint: %s", tmp);
}

// Find the Gutenprint paper name (e.g. "A4") matching a size in points.
static const char *find_papersize(const stp_vars_t *v, double pw, double ph)
{
  stp_parameter_t desc;
  const char *found = NULL;
  size_t i, count;

  stp_describe_parameter(v, "PageSize", &desc);
  if (desc.p_type == STP_PARAMETER_TYPE_STRING_LIST && desc.bounds.str)
  {
    count = stp_string_list_count(desc.bounds.str);
    for (i = 0; i < count && !found; i ++)
    {
      const char *name = stp_string_list_param(desc.bounds.str, i)->name;
      const stp_papersize_t *ps = stp_describe_papersize(v, name);

      if (ps && fabs(ps->width - pw) < 3.0 && fabs(ps->height - ph) < 3.0)
        found = ps->name;
    }
  }
  stp_parameter_description_destroy(&desc);
  return (found);
}

// ---- PAPPL raster callbacks ----
static bool mp_rstartjob(pappl_job_t *job, pappl_pr_options_t *options, pappl_device_t *device)
{
  mp_job_t *m = calloc(1, sizeof(mp_job_t));
  const stp_printer_t *pr = stp_get_printer_by_driver(STP_DRIVER);

  (void)options;
  if (!m || !pr)
    return (false);
  m->device = device;
  m->job = job;
  m->vars = stp_vars_create();
  stp_set_printer_defaults(m->vars, pr);
  stp_set_float_parameter(m->vars, "AppGamma", 1.0);
  // "Job" mode: stp_start_job() emits the Canon IVEC <StartJob> XML and
  // stp_end_job() the <EndJob>. In the default "Page" mode the StartJob is
  // never sent and the printer silently discards the data.
  stp_set_string_parameter(m->vars, "JobMode", "Job");
  stp_set_outfunc(m->vars, out_func);
  stp_set_errfunc(m->vars, err_func);
  stp_set_outdata(m->vars, m);
  stp_set_errdata(m->vars, m);
  m->image.init = im_noop;
  m->image.reset = im_noop;
  m->image.width = im_width;
  m->image.height = im_height;
  m->image.get_row = im_get_row;
  m->image.get_appname = im_appname;
  m->image.conclude = im_noop;
  m->image.rep = m;
  papplJobSetData(job, m);
  return (true);
}

static bool mp_rstartpage(pappl_job_t *job, pappl_pr_options_t *options, pappl_device_t *device, unsigned page)
{
  mp_job_t *m = (mp_job_t *)papplJobGetData(job);
  (void)device; (void)page;

  m->width = options->header.cupsWidth;
  m->height = options->header.cupsHeight;
  m->bpl = options->header.cupsBytesPerLine;
  m->bpp = options->header.cupsBitsPerPixel / 8;
  free(m->buf);
  m->buf = calloc(m->height, m->bpl);
  return (m->buf != NULL);
}

static bool mp_rwriteline(pappl_job_t *job, pappl_pr_options_t *options, pappl_device_t *device, unsigned y, const unsigned char *line)
{
  mp_job_t *m = (mp_job_t *)papplJobGetData(job);
  (void)options; (void)device;
  if (y >= m->height)
    return (false);
  memcpy(m->buf + (size_t)y * m->bpl, line, m->bpl);
  return (true);
}

static bool mp_rendpage(pappl_job_t *job, pappl_pr_options_t *options, pappl_device_t *device, unsigned page)
{
  mp_job_t *m = (mp_job_t *)papplJobGetData(job);
  stp_vars_t *v = m->vars;
  stp_dimension_t l, r, b, t;
  double xres = options->header.HWResolution[0], yres = options->header.HWResolution[1];
  double pw = options->header.PageSize[0], ph = options->header.PageSize[1];
  bool gray = (m->bpp == 1), ok;
  int cl, ct, cr, cb;

  (void)device;
  if (xres <= 0) xres = 300;
  if (yres <= 0) yres = 300;

  {
    const char *psname = find_papersize(v, pw, ph);

    if (psname)
      stp_set_string_parameter(v, "PageSize", psname);
    papplLogJob(job, PAPPL_LOGLEVEL_INFO, "Page size %.0fx%.0f pt -> Gutenprint PageSize %s", pw, ph, psname ? psname : "(custom)");
    stp_set_page_width(v, pw);
    stp_set_page_height(v, ph);
    if (psname)
    {
      // Use Gutenprint's exact dimensions for the named size (as the CUPS filter does).
      stp_dimension_t gw = 0, gh = 0;

      stp_get_media_size(v, &gw, &gh);
      if (gw > 0)
        stp_set_page_width(v, gw);
      if (gh > 0)
        stp_set_page_height(v, gh);
    }
  }
  stp_set_string_parameter(v, "ChannelBitDepth", "8");
  stp_set_string_parameter(v, "InputImageType", gray ? "Whitescale" : "RGB");
  stp_set_string_parameter(v, "PrintingMode", gray ? "BW" : "Color");
  stp_set_int_parameter(v, "NumCopies", 1);
  stp_set_int_parameter(v, "PageNumber", (int)page);

  stp_get_imageable_area(v, &l, &r, &b, &t);

  // Crop the full-page raster to Gutenprint's printable area (no scaling).
  cl = (int)ceil(l * xres / 72.0);
  ct = (int)ceil(t * yres / 72.0);
  cr = (int)floor(r * xres / 72.0);
  cb = (int)floor(b * yres / 72.0);
  if (cr > (int)m->width) cr = (int)m->width;
  if (cb > (int)m->height) cb = (int)m->height;
  m->crop_l = cl; m->crop_t = ct;
  m->out_w = cr - cl; m->out_h = cb - ct;
  if (m->out_w <= 0 || m->out_h <= 0)
    return (false);

  stp_set_left(v, cl * 72.0 / xres);
  stp_set_top(v, ct * 72.0 / yres);
  stp_set_width(v, m->out_w * 72.0 / xres);
  stp_set_height(v, m->out_h * 72.0 / yres);

  if (!m->started)
  {
    stp_start_job(v, &m->image);
    m->started = true;
  }
  ok = stp_print(v, &m->image) != 0;
  papplLogJob(job, PAPPL_LOGLEVEL_INFO, "Page %u: image %dx%d, area %.0f-%.0f x %.0f-%.0f pt, stp_print=%d, %lu bytes sent", page, m->out_w, m->out_h, (double)l, (double)r, (double)t, (double)b, (int)ok, (unsigned long)m->sent);
  if (!ok)
    papplLogJob(job, PAPPL_LOGLEVEL_ERROR, "stp_print failed (page %u)", page);
  free(m->buf);
  m->buf = NULL;
  return (ok);
}

static bool mp_rendjob(pappl_job_t *job, pappl_pr_options_t *options, pappl_device_t *device)
{
  mp_job_t *m = (mp_job_t *)papplJobGetData(job);
  (void)options; (void)device;
  if (m)
  {
    if (m->started)
      stp_end_job(m->vars, &m->image);
    stp_vars_destroy(m->vars);
    free(m->buf);
    free(m);
    papplJobSetData(job, NULL);
  }
  return (true);
}

// ---- ink status (Canon BSCCe inside the IVEC GetStatusResponse on bulk-IN) ----
//
// The printer answers every bulk-IN read with an XML GetStatusResponse whose
// <cijn:ReadData> holds BSCC fields, e.g.
//   CIR:CL=000,BK=UK;   remaining ink per cartridge: 100/070/040/010/000 or UK
//   CTK:CL,LLOW,/,BK,SETZ;  per-cartridge alert: LOW, LLOW (very low), EMP,
//                       SETZ (remaining-ink detection disabled), NO (missing)...
// Mapping taken from Canon's own cnijfilter lgmon (mp240 tables, same family).

static int bscc_cir_level(const char *rd, const char *ink)	// -> 0..100, -2 unknown
{
  const char *p = strstr(rd, "CIR:"), *end;
  char key[8];

  if (!p) return (-2);
  end = strchr(p, ';');
  snprintf(key, sizeof(key), "%s=", ink);
  for (p += 4; p && (!end || p < end); p = strchr(p, ','), p = p ? p + 1 : NULL)
    if (!strncmp(p, key, strlen(key)))
    {
      p += strlen(key);
      if (*p >= '0' && *p <= '9') return (atoi(p));
      return (-2);				// "UK" = unknown
    }
  return (-2);
}

static void bscc_ctk_alert(const char *rd, const char *ink, char *alert, size_t size)
{
  const char *p = strstr(rd, "CTK:"), *end;
  size_t len = strlen(ink);

  *alert = '\0';
  if (!p) return;
  end = strchr(p, ';');
  // groups separated by '/': "CL,LLOW" "/" "BK,SETZ"
  for (p += 4; p && (!end || p < end); )
  {
    if (!strncmp(p, ink, len) && p[len] == ',')
    {
      const char *a = p + len + 1;
      size_t n = strcspn(a, ",/;");
      if (n >= size) n = size - 1;
      memcpy(alert, a, n);
      alert[n] = '\0';
      return;
    }
    p = strpbrk(p, "/;");
    if (!p || *p == ';') return;
    p ++;
    if (*p == ',') p ++;
  }
}

static bool mp_status(pappl_printer_t *printer)
{
  static time_t	last = 0;
  pappl_device_t *dev;
  char		buf[8192], *rd, *rdend;
  ssize_t	n;
  size_t	total = 0;
  int		tries;
  pappl_supply_t supply[2];
  pappl_preason_t add = PAPPL_PREASON_NONE;
  struct { const char *key, *desc; pappl_supply_color_t color; } inks[2] =
  {
    { "BK", "Black ink cartridge (PG-510/512)", PAPPL_SUPPLY_COLOR_BLACK },
    { "CL", "Color ink cartridge (CL-511/513)", PAPPL_SUPPLY_COLOR_MULTIPLE }
  };
  int i;

  if (time(NULL) - last < 60)			// don't hog the USB port
    return (true);
  last = time(NULL);

  papplLog(papplPrinterGetSystem(printer), PAPPL_LOGLEVEL_INFO, "Reading ink status...");
  if ((dev = papplPrinterOpenDevice(printer)) == NULL)
    return (true);				// busy or offline - keep old values

  for (tries = 0; tries < 3 && total < sizeof(buf) - 1; tries ++)
  {
    if ((n = papplDeviceRead(dev, buf + total, sizeof(buf) - 1 - total)) <= 0)
      break;
    total += (size_t)n;
    buf[total] = '\0';
    if (strstr(buf, "</cijn:ReadData>"))
      break;
  }
  papplPrinterCloseDevice(printer);
  buf[total] = '\0';

  if ((rd = strstr(buf, "<cijn:ReadData>")) == NULL || (rdend = strstr(rd, "</cijn:ReadData>")) == NULL)
  {
    papplLog(papplPrinterGetSystem(printer), PAPPL_LOGLEVEL_INFO, "No BSCC status from printer (%d bytes).", (int)total);
    return (true);
  }
  rd += 15;
  *rdend = '\0';
  papplLog(papplPrinterGetSystem(printer), PAPPL_LOGLEVEL_INFO, "BSCC: %s", rd);

  memset(supply, 0, sizeof(supply));
  for (i = 0; i < 2; i ++)
  {
    char alert[16];

    supply[i].color       = inks[i].color;
    supply[i].is_consumed = true;
    supply[i].type        = PAPPL_SUPPLY_TYPE_INK_CARTRIDGE;
    supply[i].level       = bscc_cir_level(rd, inks[i].key);
    papplCopyString(supply[i].description, inks[i].desc, sizeof(supply[i].description));

    bscc_ctk_alert(rd, inks[i].key, alert, sizeof(alert));
    if (!strcmp(alert, "EMP"))
    {
      add |= PAPPL_PREASON_MARKER_SUPPLY_EMPTY;
      if (supply[i].level < 0) supply[i].level = 0;
    }
    else if (!strcmp(alert, "LOW") || !strcmp(alert, "LLOW"))
      add |= PAPPL_PREASON_MARKER_SUPPLY_LOW;
  }

  papplPrinterSetSupplies(printer, 2, supply);
  papplPrinterSetReasons(printer, add, (pappl_preason_t)((PAPPL_PREASON_MARKER_SUPPLY_EMPTY | PAPPL_PREASON_MARKER_SUPPLY_LOW) & ~add));
  return (true);
}

// ---- driver setup ----
static const char *mp_autoadd(const char *info, const char *uri, const char *id, void *data)
{
  (void)info; (void)uri; (void)data;
  if (id && strstr(id, "MDL:MP250"))
    return (DRIVER_NAME);
  return (NULL);
}

static bool mp_driver(pappl_system_t *system, const char *driver_name, const char *device_uri,
                      const char *device_id, pappl_pr_driver_data_t *d, ipp_t **attrs, void *cbdata)
{
  int i;
  (void)system; (void)device_uri; (void)device_id; (void)attrs; (void)cbdata;

  if (strcmp(driver_name, DRIVER_NAME))
    return (false);

  d->rendjob_cb = mp_rendjob;
  d->rendpage_cb = mp_rendpage;
  d->rstartjob_cb = mp_rstartjob;
  d->rstartpage_cb = mp_rstartpage;
  d->rwriteline_cb = mp_rwriteline;
  d->status_cb = mp_status;
  d->format = NULL;
  d->orient_default = IPP_ORIENT_NONE;
  d->quality_default = IPP_QUALITY_NORMAL;

  papplCopyString(d->make_and_model, "Canon PIXMA MP250", sizeof(d->make_and_model));
  d->kind = PAPPL_KIND_DOCUMENT | PAPPL_KIND_PHOTO;
  d->ppm = 8;
  d->ppm_color = 4;
  d->color_supported = PAPPL_COLOR_MODE_AUTO | PAPPL_COLOR_MODE_COLOR | PAPPL_COLOR_MODE_MONOCHROME;
  d->color_default = PAPPL_COLOR_MODE_AUTO;
  d->raster_types = PAPPL_PWG_RASTER_TYPE_SRGB_8 | PAPPL_PWG_RASTER_TYPE_SGRAY_8;
  d->duplex = PAPPL_DUPLEX_NONE;
  d->sides_supported = PAPPL_SIDES_ONE_SIDED;
  d->sides_default = PAPPL_SIDES_ONE_SIDED;

  d->num_resolution = 2;
  d->x_resolution[0] = d->y_resolution[0] = 300;
  d->x_resolution[1] = d->y_resolution[1] = 600;
  d->x_default = d->y_default = 300;

  d->left_right = 340;   // 3.4 mm
  d->bottom_top = 340;
  d->borderless = false;

  d->num_media = (int)(sizeof(media_list) / sizeof(media_list[0]));
  for (i = 0; i < d->num_media; i ++)
    d->media[i] = media_list[i];
  d->num_source = 1;
  d->source[0] = "main";
  d->num_type = 1;
  d->type[0] = "stationery";

  papplCopyString(d->media_default.size_name, "iso_a4_210x297mm", sizeof(d->media_default.size_name));
  papplCopyString(d->media_ready[0].size_name, "iso_a4_210x297mm", sizeof(d->media_ready[0].size_name));
  papplCopyString(d->media_ready[0].source, "main", sizeof(d->media_ready[0].source));
  papplCopyString(d->media_ready[0].type, "stationery", sizeof(d->media_ready[0].type));
  papplCopyString(d->media_default.source, "main", sizeof(d->media_default.source));
  papplCopyString(d->media_default.type, "stationery", sizeof(d->media_default.type));

  {
    pwg_media_t *pwg = pwgMediaForPWG(d->media_ready[0].size_name);

    if (pwg)
    {
      d->media_ready[0].bottom_margin = d->bottom_top;
      d->media_ready[0].top_margin    = d->bottom_top;
      d->media_ready[0].left_margin   = d->left_right;
      d->media_ready[0].right_margin  = d->left_right;
      d->media_ready[0].size_width    = pwg->width;
      d->media_ready[0].size_length   = pwg->length;
      d->media_ready[0].tracking      = PAPPL_MEDIA_TRACKING_MARK;
      d->media_default = d->media_ready[0];
    }
  }
  return (true);
}

int main(int argc, char *argv[])
{
  stp_init();
  return (papplMainloop(argc, argv, "1.0", NULL, (int)(sizeof(drivers) / sizeof(drivers[0])),
                        drivers, mp_autoadd, mp_driver, NULL, NULL, NULL, NULL, NULL));
}
