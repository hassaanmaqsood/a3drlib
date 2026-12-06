#include "eng_export.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

/* Out-of-core, out-of-process by design (architecture doc Section 4,
 * DWG row): 0 bytes of DWG-writing code in this library. We write a
 * real DXF with our own eng_export_dxf(), then shell out to a
 * converter binary -- dxf2dwg (GNU LibreDWG, GPLv3) or the ODA File
 * Converter CLI. This keeps the GPLv3 dependency a separate process,
 * never linked into a permissively-licensed core.
 *
 * converter_path: absolute or PATH-resolved name of the dxf2dwg (or
 * compatible) binary. Returns 0 on success, -1 if the DXF write
 * failed, the subprocess could not be spawned, or it exited non-zero. */
int eng_export_dwg_bridge(const char *converter_path, const char *dxf_tmp_path,
                           const char *dwg_out_path, const hlr_seg_t *segs,
                           int n, double scale) {
  FILE *f = fopen(dxf_tmp_path, "w");
  if (!f) return -1;
  int rc = eng_export_dxf(f, segs, n, scale);
  fclose(f);
  if (rc != 0) return -1;

  pid_t pid = fork();
  if (pid < 0) return -1;
  if (pid == 0) {
    execlp(converter_path, converter_path, dxf_tmp_path, "-o", dwg_out_path, (char*)NULL);
    _exit(127); /* execlp only returns on failure */
  }
  int status = 0;
  if (waitpid(pid, &status, 0) < 0) return -1;
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return -1;
  return 0;
}
