idf_component_register(
    SRCS "main.cpp"
    INCLUDE_DIRS "."
    REQUIRES driver nvs_flash esp_wifi esp_event esp_netif mqtt json
    EMBED_TXTFILES "../certs/AmazonRootCA1.pem"
                   "../certs/certificate.pem.crt"
                   "../certs/private.pem.key"
)