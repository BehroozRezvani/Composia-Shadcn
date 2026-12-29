# Several incompatible development snapshots all report 0.4.0-dev.
# Check the headers exported by the actual targets, including source builds.
function(shadcn_require_api target header method)
    get_target_property(paths ${target} INTERFACE_INCLUDE_DIRECTORIES)
    foreach(path IN LISTS paths)
        if(path MATCHES "^[$]<BUILD_INTERFACE:(.+)>$")
            set(path "${CMAKE_MATCH_1}")
        endif()
        if(EXISTS "${path}/composia/${header}.hpp")
            file(STRINGS "${path}/composia/${header}.hpp" api REGEX "void[ ]+${method}[(]")
            if(api)
                return()
            endif()
            break()
        endif()
    endforeach()
    set(_shadcn_error
        "Composia Shadcn needs Composia 0.4 with ${method} (tested with 93e7dd8). Update your Composia target or installed SDK, or put the Shadcn overlay first."
        PARENT_SCOPE)
endfunction()
set(_shadcn_error "")
shadcn_require_api(Composia::Controls Control set_drag_travel)
shadcn_require_api(Composia::Controls Picker set_vertical_padding)
