# The version a build is stamped with. Only a release build (TNFS_RELEASE=ON, as the release workflows configure) carries the bare version, from the git tag the tree sits
# on (v0.9.0 -> 0.9.0); any other build, a development tree on that same tag included, is <project version>-dev+<short hash>: it must not pass for the release (in
# the log, in a bug report, in the counters). TNFS_VERSION_OVERRIDE (e.g. from CI) wins over both, and keeps a "-dev" too outside a release build.
function(tnfs_version_pick out release tag hash project override)
    if(override)
        set(version "${override}")
        if(NOT release AND NOT version MATCHES "-dev")
            string(REGEX REPLACE "^([0-9.]+)(-[^+]*)?" "\\1-dev" version "${version}")
        endif()
    elseif(release AND tag)
        string(REGEX REPLACE "^v" "" version "${tag}")
    elseif(hash)
        set(version "${project}-dev+${hash}")
    else()
        set(version "${project}-dev")
    endif()
    set(${out} "${version}" PARENT_SCOPE)
endfunction()
