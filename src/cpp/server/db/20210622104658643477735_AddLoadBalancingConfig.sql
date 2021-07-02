/* Creates Cluster table to manage load-balancing nodes */
CREATE TABLE cluster(
   /* The id of the Cluster */
   id text NOT NULL,

   /* Hash of cluster's secure cookie key, used to generate mismatch warnings */
   key_hash text,

   /* Protocol used to connect between nodes, either "http", "https", or "https_noverify" */
   protocol text DEFAULT 'http',

   PRIMARY KEY (id)
);

/* Creates Node table to store each load-balancing node */
CREATE TABLE node(
  /* The id of the node */
  id text NOT NULL,

  /* Foreign key to cluster to which the node belongs */
  cluster_id text NOT NULL,

  /* Hostname or IP address */
  host text,

  /* Port to connect to; defaults to 443 for https and 8787 for http */
  port text,

  /* IP address if resolved from host */
  ipv4 text,

  /* The date time the the node was last seen */
  last_seen text,
  
  /* Status of node: "starting", "online", "offline", etc. */
  status text,

  PRIMARY KEY(id),
  FOREIGN KEY(cluster_id) REFERENCES cluster(id),
  UNIQUE(host)
);

