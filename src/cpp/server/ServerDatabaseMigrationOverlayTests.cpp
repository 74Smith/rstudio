#include <map>
#include <string>
#include "ServerDatabaseDataset.hpp"
namespace rstudio {
namespace server {
namespace db {
namespace overlay {

    void overlayDatasetPath(std::map<DatasetVersion, std::map<DatasetType, std::string>>& datasetPath)
    {
        datasetPath[JulietRose][Sqlite]     = "db/test/juliet-rose-1.4.1717.workbench.sqlite.sql";
        datasetPath[JulietRose][Postgres]   = "db/test/juliet-rose-1.4.1717.workbench.postgresql";
        datasetPath[GhostOrchid][Sqlite]    = "db/test/ghost-orchid-2021.09.1-372.workbench.sqlite.sql";
        datasetPath[GhostOrchid][Postgres]  = "db/test/ghost-orchid-2021.09.1-372.workbench.postgresql";
    }

} // namespace overlay
} // namespace db
} // namespace server
} // namespace rstudio
