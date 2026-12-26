#include "game/sys/car_radar_of.h"

#include "game/race/car_registry.h"
#include "game/sys/car_pieces.h"
#include "game/sys/port_log.h"

RadarBox car_radar_of(int car)
{
    RadarBox r = { RADAR_DASH, 0, 0 };
    CarPieceCard card;
    if (car_registry_is_added(car) && car_pieces_card(car, &card) && card.info.radar_detector[0] != '\0' &&
        !radar_box_parse(card.info.radar_detector, &r))
        port_log("radar detector: %s: radar_detector=%s is not read\n", card.info.id, card.info.radar_detector);
    return r;
}

SpeedDigits car_speed_digits_of(int car)
{
    SpeedDigits at = { 0, 0, 0 };
    CarPieceCard card;
    if (car_registry_is_added(car) && car_pieces_card(car, &card) && card.info.speed_digits[0] != '\0' && !speed_digits_parse(card.info.speed_digits, &at))
        port_log("speed in figures: %s: speed_digits=%s is not read\n", card.info.id, card.info.speed_digits);
    return at;
}

RpmBar car_rpm_bar_of(int car)
{
    RpmBar at = { 0, 0, 0 };
    CarPieceCard card;
    if (car_registry_is_added(car) && car_pieces_card(car, &card) && card.info.rpm_bar[0] != '\0' && !rpm_bar_parse(card.info.rpm_bar, &at))
        port_log("rev bar: %s: rpm_bar=%s is not read\n", card.info.id, card.info.rpm_bar);
    return at;
}
