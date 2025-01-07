#include <map>
#include <string>
#include "ServerDatabaseDataset.hpp"
namespace rstudio {
namespace server {
namespace db {
namespace overlay {

    void overlayDatasetPath(std::map<DatasetVersion, std::map<DatasetType, std::string>>& datasetPath)
    {
        datasetPath[JulietRose][Sqlite]         = "db/test/juliet-rose-1.4.1717.workbench.sqlite.sql";
        datasetPath[JulietRose][Postgres]       = "db/test/juliet-rose-1.4.1717.workbench.postgresql";
        datasetPath[GhostOrchid][Sqlite]        = "db/test/ghost-orchid-2021.09.1-372.workbench.sqlite.sql";
        datasetPath[GhostOrchid][Postgres]      = "db/test/ghost-orchid-2021.09.1-372.workbench.postgresql";
        datasetPath[PrairieTrillium][Sqlite]    = "db/test/prairie-trillium-2022.02.3-492.workbench.sqlite.sql";
        datasetPath[PrairieTrillium][Postgres]  = "db/test/prairie-trillium-2022.02.3-492.workbench.postgresql";
        datasetPath[SpottedWakerobin][Sqlite]   = "db/test/spotted-wakerobin-2022.07.2-576.workbench.sqlite.sql";
        datasetPath[SpottedWakerobin][Postgres] = "db/test/spotted-wakerobin-2022.07.2-576.workbench.postgresql";
        datasetPath[ElsbethGeranium][Sqlite]    = "db/test/elsbeth-geranium-2022.12.0-353.workbench.sqlite.sql";
        datasetPath[ElsbethGeranium][Postgres]  = "db/test/elsbeth-geranium-2022.12.0-353.workbench.postgresql";
        datasetPath[CherryBlossom][Sqlite]      = "db/test/cherry-blossom-2023.03.2-454.workbench.sqlite.sql";
        datasetPath[CherryBlossom][Postgres]    = "db/test/cherry-blossom-2023.03.2-454.workbench.postgresql";
        datasetPath[MountainHydrangea][Sqlite]  = "db/test/mountain-hydrangea-2023.06.2-561.workbench.sqlite.sql";
        datasetPath[MountainHydrangea][Postgres]= "db/test/mountain-hydrangea-2023.06.2-561.workbench.postgresql";
        datasetPath[DesertSunflower][Sqlite]    = "db/test/desert-sunflower-2023.09.1-494.workbench.sqlite.sql";
        datasetPath[DesertSunflower][Postgres]  = "db/test/desert-sunflower-2023.09.1-494.workbench.postgresql";
        datasetPath[OceanStorm][Sqlite]         = "db/test/ocean-storm-2023.12.1-402.workbench.sqlite.sql";
        datasetPath[OceanStorm][Postgres]       = "db/test/ocean-storm-2023.12.1-402.workbench.postgresql";
        datasetPath[ChocolateCosmos][Sqlite]    = "db/test/chocolate-cosmos-2024.04.2-764.workbench.sqlite.sql";
        datasetPath[ChocolateCosmos][Postgres]  = "db/test/chocolate-cosmos-2024.04.2-764.workbench.postgresql";
    }

} // namespace overlay
} // namespace db
} // namespace server
} // namespace rstudio
