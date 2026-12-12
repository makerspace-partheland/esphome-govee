import json

SOURCE = (
    (
        "https://raw.githubusercontent.com/Beshelmek/govee_ble_lights/"
        "fc13097ef54c7b4a77f044659c138965e8b2d91a/custom_components/govee-ble-lights/jsons/H6056.json"
    ),
    "45bcabf6e3907b822be927409af64b00c0e08f1cf76c5ce89696a1da1ceb634b",
)


def confirmed_rows(data):
    for category in json.loads(data)["data"]["categories"]:
        for scene in category["scenes"]:
            (effect,) = scene["lightEffects"]
            yield {
                "name": scene["sceneName"],
                "code": effect["sceneCode"],
                "param": effect["scenceParam"],
            }
