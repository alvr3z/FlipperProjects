#include <furi.h>
#include <gui/gui.h>
#include <input/input.h>
#include <rpc/rpc_app.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

// Tag define is the application identifier for debugging logs
#define TAG "RCE_APP"

// Message buffer configuration.
#define MESSAGE_BUFFER_SIZE 128 // message buffer sync with android app
#define MAX_MESSAGE_SIZE (MESSAGE_BUFFER_SIZE - 1)

// Display configuration.
#define CHARACTERS_PER_PAGE 70
#define CHARACTERS_PER_LINE 21
#define LINES_PER_PAGE 3

// App structure
typedef struct {
    FuriMessageQueue* input_queue; // message queue
    FuriMutex* message_mutex; // protects shared message data
    // GUI Resources
    ViewPort* view_port; // App View Port
    Gui* gui; // GUI Instance
    // RPC Session context
    RpcAppSystem* rpc; 
    // Received text buffer
    char message[MESSAGE_BUFFER_SIZE];
    // Reception statistics.
    uint32_t received_messages;
    uint32_t rejected_messages;

    // Current message page.
    size_t current_page;

    bool running;
    bool rpc_connected;
} BasicApp;

// RPC Application
static RpcAppSystem* basic_app_get_rpc_context(const char* args) {
    if(!args || args[0] == '\0') {
        return NULL;
    }

    unsigned long rpc_pointer = 0;

    /*
     * RPC-launched applications normally receive:
     *
     * RPC AABBCCDD
     */
    if(sscanf(args, "RPC %lX", &rpc_pointer) != 1) {
        return NULL;
    }

    if(rpc_pointer == 0) {
        return NULL;
    }

    return (RpcAppSystem*)(uintptr_t)rpc_pointer;
}

static void basic_app_set_message(
    BasicApp* app, // App creation
    const char* message, // string message
    bool connected) {
    // Validate app was created successfully
    if(!app || !message) {
        return;
    }

    furi_mutex_acquire(app->message_mutex, FuriWaitForever);
    // Copy message content
    strncpy(
        app->message,
        message,
        MESSAGE_BUFFER_SIZE - 1);
    
    app->message[MESSAGE_BUFFER_SIZE - 1] = '\0';
    app->rpc_connected = connected;

    furi_mutex_release(app->message_mutex);

    view_port_update(app->view_port);
}

static bool basic_app_set_received_bytes(BasicApp* app, const uint8_t* data, size_t size) {
    // Validate the application context.
    if(!app) {
        return false;
    }
    // Validate payload pointer and size.
    if(!data || size == 0 || size > MESSAGE_BUFFER_SIZE) {

        furi_mutex_acquire(app->message_mutex, FuriWaitForever);

        app->rejected_messages++;

        furi_mutex_release(app->message_mutex);

        FURI_LOG_W(
            TAG,
            "Invalid payload: %u bytes",
            (unsigned int)size);

        return false;
    }

    // Reject embedded null bytes.
    if(memchr(data, '\0', size) != NULL) {

        furi_mutex_acquire(app->message_mutex, FuriWaitForever);

        app->rejected_messages++;

        furi_mutex_release(app->message_mutex);

        FURI_LOG_W(TAG, "Embedded null byte");

        return false;
    }
    // Protect the shared message buffer
    furi_mutex_acquire(app->message_mutex, FuriWaitForever);

    // if(copy_size >= MESSAGE_BUFFER_SIZE) {
    //     copy_size = MESSAGE_BUFFER_SIZE - 1;
    // }

    // Copy the incoming bytes
    memcpy(app->message, data, size);

    // Convert the byte buffer into a valid C string
    app->message[size] = '\0';
    
    // Reset pagination for the new message.
    app->current_page = 0;

    // Update reception statistics.
    app->received_messages++;
 


    app->rpc_connected = true;

    furi_mutex_release(app->message_mutex);
    FURI_LOG_I(
        TAG,
        "Received %u bytes",
        (unsigned int)size);

    view_port_update(app->view_port); // GUI Refresh
    
    return true;
}

static void basic_app_draw_callback(
    Canvas* canvas,
    void* context) {

    furi_assert(canvas);
    furi_assert(context);

    BasicApp* app = context;

    char local_message[MESSAGE_BUFFER_SIZE];
    char status[32];
    char footer[32];

    bool connected;
    uint32_t received;
    size_t page;

    // Take a synchronized snapshot of the application state.
    furi_mutex_acquire(
        app->message_mutex,
        FuriWaitForever);

    memcpy(
        local_message,
        app->message,
        sizeof(local_message));

    local_message[MESSAGE_BUFFER_SIZE - 1] = '\0';

    connected = app->rpc_connected;
    received = app->received_messages;
    page = app->current_page;

    furi_mutex_release(app->message_mutex);

    size_t length = strlen(local_message);

    // Calculate the total number of display pages.
    size_t total_pages =(length + CHARACTERS_PER_PAGE - 1) /CHARACTERS_PER_PAGE;

    if(total_pages == 0) {
        total_pages = 1;
    }

    if(page >= total_pages) {
        page = total_pages - 1;
    }

    canvas_clear(canvas);

    // Draw application title.
    canvas_set_font(canvas, FontPrimary);

    canvas_draw_str_aligned(
        canvas,
        64,
        9,
        AlignCenter,
        AlignBottom,
        "RPC Text Viewer");

    canvas_draw_line(canvas, 0, 12, 127, 12);

    canvas_set_font(canvas, FontSecondary);

    // Draw connection status and message counter.
    snprintf(
        status,
        sizeof(status),
        "RPC:%s RX:%lu",
        connected ? "ON" : "OFF",
        (unsigned long)received);

    canvas_draw_str(canvas, 2, 22, status);

    // Determine where the current page begins.
    size_t offset = page * CHARACTERS_PER_PAGE;

    // Draw up to three lines.
    for(size_t i = 0; i < LINES_PER_PAGE; i++) {


        char line[CHARACTERS_PER_LINE + 1] = {0};

        size_t position =
            offset + i * CHARACTERS_PER_LINE;

        if(position >= length) {
            break;
        }

        size_t remaining = length - position;

        size_t copy_size =
            remaining < CHARACTERS_PER_LINE ?
                remaining :
                CHARACTERS_PER_LINE;

        memcpy(
            line,
            local_message + position,
            copy_size);

        line[copy_size] = '\0';

        canvas_draw_str(
            canvas,
            2,
            33 + i * 9,
            line);
    }

    canvas_draw_line(canvas, 0, 54, 127, 54);

    // Draw pagination and available controls.
    snprintf(
        footer,
        sizeof(footer),
        "OK:CLR %u/%u BACK",
        (unsigned int)(page + 1),
        (unsigned int)total_pages);

    canvas_draw_str(canvas, 2, 63, footer);
}

static void basic_app_input_callback(
    InputEvent* input_event,
    void* context) {

    furi_assert(input_event);
    furi_assert(context);

    FuriMessageQueue* input_queue = context;

    furi_message_queue_put(
        input_queue,
        input_event,
        0);
}

static void basic_app_rpc_callback(
    const RpcAppSystemEvent* event,
    void* context) {

    furi_assert(event);
    furi_assert(context);

    BasicApp* app = context;

    switch(event->type) {
    case RpcAppEventTypeDataExchange: {
        bool success = false;

        // if( event->data.type == RpcAppSystemEventDataTypeBytes &&
        //     event->data.bytes.ptr) {
        success = basic_app_set_received_bytes(app,event->data.bytes.ptr,event->data.bytes.size);
        // }

        if(app->rpc) {
            rpc_system_app_confirm(app->rpc, success);
        }

        break;
    }

    case RpcAppEventTypeAppExit:
        if(app->rpc) {
            rpc_system_app_confirm(
                app->rpc,
                true);
        }

        app->running = false;
        break;

    case RpcAppEventTypeSessionClose:
        /*
         * Do not call RPC functions after this event.
         */
        app->rpc = NULL;

        basic_app_set_message(
            app,
            "Session closed",
            false);

        app->running = false;
        break;

    case RpcAppEventTypeLoadFile:
    case RpcAppEventTypeButtonPress:
    case RpcAppEventTypeButtonRelease:
    case RpcAppEventTypeButtonPressRelease:
        if(app->rpc) {
            rpc_system_app_confirm(
                app->rpc,
                false);
        }
        break;

    case RpcAppEventTypeInvalid:
    default:
        break;
    }
}

static BasicApp* basic_app_alloc(void) {
    BasicApp* app = malloc(sizeof(BasicApp));

    if(!app) {
        return NULL;
    }

    memset(app, 0, sizeof(BasicApp));

    app->running = true;

    strncpy(
        app->message,
        "Starting...",
        MESSAGE_BUFFER_SIZE - 1);

    app->input_queue =
        furi_message_queue_alloc(
            8,
            sizeof(InputEvent));

    app->message_mutex =
        furi_mutex_alloc(
            FuriMutexTypeNormal);

    app->view_port =
        view_port_alloc();

    if(
        !app->input_queue ||
        !app->message_mutex ||
        !app->view_port) {

        if(app->view_port) {
            view_port_free(
                app->view_port);
        }

        if(app->message_mutex) {
            furi_mutex_free(
                app->message_mutex);
        }

        if(app->input_queue) {
            furi_message_queue_free(
                app->input_queue);
        }

        free(app);
        return NULL;
    }

    view_port_draw_callback_set(
        app->view_port,
        basic_app_draw_callback,
        app);

    view_port_input_callback_set(
        app->view_port,
        basic_app_input_callback,
        app->input_queue);

    app->gui =
        furi_record_open(RECORD_GUI);

    gui_add_view_port(
        app->gui,
        app->view_port,
        GuiLayerFullscreen);

    return app;
}

static void basic_app_free(BasicApp* app) {
    if(!app) {
        return;
    }
    // Remove View
    if(app->gui && app->view_port) {
        gui_remove_view_port(app->gui, app->view_port);
    }
    // Reset Viewport
    if(app->view_port) {
        view_port_free(app->view_port);
    }
    // Close GUI
    if(app->gui) {
        furi_record_close(RECORD_GUI);
    }

    if(app->message_mutex) {
        furi_mutex_free(app->message_mutex);
    }

    if(app->input_queue) {
        furi_message_queue_free(app->input_queue);
    }

    free(app);
}

/**
 * Handles physical buttons for the text viewer.
 */
static void basic_app_handle_input(
    BasicApp* app,
    const InputEvent* event) {

    // Ignore release and repeat events.
    if(event->type != InputTypePress) {
        return;
    }

    furi_mutex_acquire(
        app->message_mutex,
        FuriWaitForever);

    size_t length = strlen(app->message);

    size_t total_pages =
        (length + CHARACTERS_PER_PAGE - 1) /
        CHARACTERS_PER_PAGE;

    if(total_pages == 0) {
        total_pages = 1;
    }

    switch(event->key) {

    case InputKeyBack:

        // Request application shutdown.
        app->running = false;
        break;

    case InputKeyOk:

        // Clear the received message.
        memset(
            app->message,
            0,
            MESSAGE_BUFFER_SIZE);

        app->current_page = 0;
        break;

    case InputKeyRight:
    case InputKeyDown:

        // Move to the next message page.
        if(app->current_page + 1 < total_pages) {
            app->current_page++;
        }

        break;

    case InputKeyLeft:
    case InputKeyUp:

        // Move to the previous message page.
        if(app->current_page > 0) {
            app->current_page--;
        }

        break;

    default:
        break;
    }

    furi_mutex_release(app->message_mutex);

    view_port_update(app->view_port);
}

int32_t rce_app_main(void* argument) {
    BasicApp* app = basic_app_alloc();
    // Validate App is available
    if(!app) {
        return -1;
    }
    // Get RPC
    app->rpc = basic_app_get_rpc_context(argument);
    // Validate RPC conection
    if(app->rpc) {
        app->rpc_connected = true;

        basic_app_set_message(
            app,
            "Waiting for text...",
            true);

        rpc_system_app_set_callback(
            app->rpc,
            basic_app_rpc_callback,
            app);

        /*
         * Informs Android that the RPC-started FAP is ready.
         */
        rpc_system_app_send_started(app->rpc);

        basic_app_handle_input(
            app,
            &(InputEvent){
                .type = InputTypePress,
                .key = InputKeyOk});
    } else {
        basic_app_set_message(
            app,
            "Launch from phone",
            false);
    }

    InputEvent input_event;

    while(app->running) {
        FuriStatus status = furi_message_queue_get(
                app->input_queue,
                &input_event,
                100
            );
        
        if(status != FuriStatusOk) {
            continue;
        }

        if(
            input_event.type == InputTypePress &&
            input_event.key == InputKeyBack) {

            app->running = false;
        }
    }

    if(app->rpc) {
        rpc_system_app_set_callback(
            app->rpc,
            NULL,
            NULL);

        rpc_system_app_send_exited(app->rpc);
    }

    basic_app_free(app);

    return 0;
}