cmake_minimum_required(VERSION 3.20)
include("${CMAKE_CURRENT_LIST_DIR}/campaign_directory.cmake")
new_campaign_directory(dir)
set(data "${dir}")
set(environment "SDL_VIDEO_DRIVER=dummy" "SDL_VIDEODRIVER=dummy" "SDL_RENDER_DRIVER=software")
if(APPLE)
    set(offscreen --offscreen)
    set(data "${dir}/Library/Application Support/Jiangfengyuan/Simulator")
    list(APPEND environment "HOME=${dir}" "CFFIXED_USER_HOME=${dir}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E env ${environment}
    "${PROGRAM}" --compat --world-check ${offscreen} --output-dir "经营验收" --width 720 --height 480 --text-scale 200
    WORKING_DIRECTORY "${dir}" RESULT_VARIABLE rc TIMEOUT 120)
if(NOT "${rc}" STREQUAL "0" OR NOT EXISTS "${dir}/经营验收/09-first-day.bmp"
   OR NOT EXISTS "${dir}/经营验收/01-archive-preview.bmp"
   OR NOT EXISTS "${dir}/经营验收/01-opening-3.bmp"
   OR NOT EXISTS "${dir}/经营验收/01-empty.bmp"
   OR NOT EXISTS "${dir}/经营验收/34-opening-3.bmp"
   OR NOT EXISTS "${dir}/经营验收/36-conflict.bmp"
   OR NOT EXISTS "${dir}/经营验收/37-readonly.bmp"
   OR NOT EXISTS "${dir}/经营验收/06-stocked.bmp"
   OR NOT EXISTS "${dir}/经营验收/10-evening.bmp"
   OR NOT EXISTS "${dir}/经营验收/05-find.bmp"
   OR NOT EXISTS "${dir}/经营验收/history-closed.bmp"
   OR NOT EXISTS "${dir}/经营验收/history-trade.bmp"
   OR NOT EXISTS "${dir}/经营验收/history-sources.bmp"
   OR NOT EXISTS "${dir}/经营验收/history-local.bmp"
   OR NOT EXISTS "${dir}/经营验收/22-ready.bmp"
   OR NOT EXISTS "${dir}/经营验收/02-realistic.bmp"
   OR NOT EXISTS "${dir}/经营验收/11-compare.bmp"
   OR NOT EXISTS "${dir}/经营验收/12-limits.bmp"
   OR NOT EXISTS "${dir}/经营验收/13-periods.bmp"
   OR NOT EXISTS "${dir}/经营验收/13-week.bmp"
   OR NOT EXISTS "${dir}/经营验收/13-forecast.bmp"
   OR NOT EXISTS "${dir}/经营验收/13-paused.bmp"
   OR NOT EXISTS "${dir}/经营验收/13-revise.bmp"
   OR NOT EXISTS "${dir}/经营验收/13-month.bmp"
   OR NOT EXISTS "${dir}/经营验收/27-week.bmp"
   OR NOT EXISTS "${dir}/经营验收/31-restart.bmp"
   OR NOT EXISTS "${dir}/经营验收/Worlds/world-independent.sqlite3")
    message(FATAL_ERROR "World desktop check failed in ${dir} (${rc})")
endif()
# Reopen a paused world in a second process. A successful menu launch or
# a stale legacy controller's empty cash balance is not evidence of a resume.
function(check_launch expected)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env ${environment}
        "${PROGRAM}" --compat --quit-after-frames 3 ${ARGN}
        WORKING_DIRECTORY "${dir}" RESULT_VARIABLE rc OUTPUT_VARIABLE log ERROR_VARIABLE err TIMEOUT 30)
    string(FIND "${log}" "${expected}" match)
    if(NOT "${rc}" STREQUAL "0" OR match EQUAL -1)
        message(FATAL_ERROR "Unexpected resume in ${dir} (${rc}) \n${log}\n${err}")
    endif()
endfunction()
check_launch("World menu")
file(GLOB slots "${data}/Worlds/*.sqlite3")
if(NOT IS_DIRECTORY "${data}/Worlds" OR slots OR EXISTS "${data}/gui-main.sqlite3")
    message(FATAL_ERROR "The home screen created a campaign")
endif()
# The 4,500 teaching basket belongs to Guangzhou retail. Finance starts
# with 45 days at the historically calibrated wage and rent indices.
set(report "World resume: route=finance date=2010-01-01 08:00 week=1 cash=CNY 4,405.5 revision=0")
check_launch("${report}" --start finance --slot bank)
file(SHA256 "${data}/Worlds/world-bank.sqlite3" original)
check_launch("${report}" --slot bank)
file(SHA256 "${data}/Worlds/world-bank.sqlite3" reopened)
if(NOT original STREQUAL reopened)
    message(FATAL_ERROR "Reopening a paused campaign changed it")
endif()
remove_campaign_directory("${dir}")
