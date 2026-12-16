#include "jes-native-panel.h"
#include <string.h>

ptrdiff_t jes_isolated_panel_v1(const char *request_json, char *output, size_t capacity) {
    (void)request_json;
    static const char response[] = "{\"rows\":[{\"text\":\"Hello from a separate native worker\"},{\"text\":\"Refresh\",\"action\":\"refresh\"}]}";
    const size_t written = sizeof(response)-1;
    if(capacity < written) return -1;
    memcpy(output,response,written);
    return (ptrdiff_t)written;
}
